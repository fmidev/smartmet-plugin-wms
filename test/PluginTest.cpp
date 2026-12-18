#include <boost/algorithm/string.hpp>
#include <macgyver/Exception.h>
#include <gis/GdalRegister.h>
#include <macgyver/StaticCleanup.h>
#include <spine/HTTP.h>
#include <spine/HandlerView.h>
#include <spine/Options.h>
#include <spine/Reactor.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

static const int testtimeout = 900;  // Seconds a single test is allowed to run

namespace SmartMet
{
namespace MyTest
{
typedef boost::function<void(SmartMet::Spine::Reactor& reactor)> PreludeFunction;

}  // namespace MyTest
}  // namespace SmartMet

// ----------------------------------------------------------------------
// IMPLEMENTATION DETAILS
// ----------------------------------------------------------------------

namespace
{
// ---------------------------------------------------------------------
namespace ba = boost::algorithm;

std::vector<std::string> read_file(const std::string& fn)
{
  std::ifstream input(fn.c_str());
  std::vector<std::string> result;
  std::string line;
  while (std::getline(input, line))
  {
    result.push_back(ba::trim_right_copy_if(line, ba::is_any_of("\r\n")));
  }
  return result;
}

// ----------------------------------------------------------------------

namespace fs = std::filesystem;

// ----------------------------------------------------------------------

std::string get_file_contents(const std::filesystem::path& filename)
{
  std::string content;
  std::ifstream in(filename.c_str());
  if (in)
    content.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return content;
}

// ----------------------------------------------------------------------

void put_file_contents(const std::filesystem::path& filename, const std::string& data)
{
  std::ofstream out(filename.c_str());
  if (out)
  {
    out << data;
    out.close();
  }
  else
    std::cerr << "Failed to open " << filename << " for writing" << std::endl;
}

// ----------------------------------------------------------------------

std::string get_full_response(SmartMet::Spine::HTTP::Response& response)
{
  std::string result = response.getContent();

  if (result.empty())
    return result;

  if (response.hasStreamContent())
  {
    while (true)
    {
      std::string tmp = response.getContent();
      if (tmp.empty())
        break;
      result += tmp;
    }
  }

  return result;
}

// ----------------------------------------------------------------------
// Request the ETag of each request line and compare them to the first one

std::string compare_etags(SmartMet::Spine::Reactor& reactor, const std::string& input)
{
  std::vector<std::string> lines;
  boost::algorithm::split(lines, input, boost::algorithm::is_any_of("\n"));

  std::string result;
  std::optional<std::string> first;
  int n = 0;
  for (auto line : lines)
  {
    boost::algorithm::trim(line);
    if (line.empty())
      continue;
    ++n;

    auto query = SmartMet::Spine::HTTP::parseRequest(line + "\r\nX-Request-ETag: true\r\n\r\n");
    if (query.first != SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      throw std::runtime_error("Failed to parse request " + std::to_string(n));

    SmartMet::Spine::HTTP::Response response;
    auto view = reactor.getHandlerView(*query.second);
    if (!view)
      throw std::runtime_error("Failed to handle request " + std::to_string(n));
    view->handle(reactor, *query.second, response);

    auto etag = response.getHeader("ETag");
    result += "request " + std::to_string(n) + ": ";
    if (!etag)
      result += "no ETag";
    else if (!first)
      result += "ETag";
    else if (*etag == *first)
      result += "same ETag as request 1";
    else
      result += "different ETag than request 1";
    result += "\n";

    if (!first)
      first = etag;
  }
  return result;
}
}  // namespace

namespace SmartMet
{
namespace MyTest
{
void test(SmartMet::Spine::Options& options, PreludeFunction prelude)
{
  try
  {
    Fmi::StaticCleanup::AtExit cleanup;
    // Register the GDAL drivers before the engines initialize in parallel, as smartmetd does
    Fmi::gdalRegisterAll();
    options.parseConfig();
    auto* reactor = new SmartMet::Spine::Reactor(options);
    reactor->init();
    if (reactor->isShuttingDown())
    {
      // Wait for the shutdown threads to finish, or exit() would run the static destructors
      // and unload the plugins while they still run
      reactor->shutdown();
      throw Fmi::Exception::Trace(BCP,
                                  "SmartMet::Spine::Reactor shutdown detected while init phase.");
    }
    prelude(*reactor);

    std::cout << "OK" << std::endl;

    std::string command;
    while (getline(std::cin, command))
    {
      if (command == "quit")
        break;

      using std::cout;
      using std::endl;
      using std::string;
      using std::filesystem::path;

      path inputfile("input");
      inputfile /= command;

      bool ok = true;

      // Set timeout for this test
      alarm(testtimeout);

      string input = get_file_contents(inputfile);

      // emacs keeps messing up the newlines, easier to make sure
      // the ending is correct this way, but do NOT touch POST queries

      if (boost::algorithm::ends_with(inputfile.string(), ".get"))
      {
        boost::algorithm::trim(input);
        input += "\r\n\r\n";
      }

      path resultfile = path("failures") / command;
      std::filesystem::create_directories(resultfile.parent_path());

      // An etag_*.get file has one request per line. The result tells for each request
      // whether its ETag is the same as that of the first one: settings that change the
      // output must change the ETag too.
      if (boost::algorithm::starts_with(inputfile.filename().string(), "etag_"))
      {
        try
        {
          put_file_contents(resultfile, compare_etags(*reactor, input));
        }
        catch (const std::exception& e)
        {
          cout << "EXCEPTION: " << e.what() << endl;
          put_file_contents(resultfile, "");
        }
        alarm(0);
        cout << "DONE" << endl;
        continue;
      }

      auto query = SmartMet::Spine::HTTP::parseRequest(input);

      if (query.first == SmartMet::Spine::HTTP::ParsingStatus::COMPLETE)
      {
        try
        {
          SmartMet::Spine::HTTP::Response response;

          auto view = reactor->getHandlerView(*query.second);
          if (!view)
          {
            ok = false;
            cout << "FAILED TO HANDLE REQUEST STRING" << endl;
          }
          else
          {
            view->handle(*reactor, *query.second, response);

            string result = get_full_response(response);

            if (ok)
              put_file_contents(resultfile, result);
          }
        }
        catch (const std::exception& e)
        {
          ok = false;
          cout << "EXCEPTION: " << e.what() << endl;
        }
        catch (...)
        {
          ok = false;
          cout << "UNKNOWN EXCEPTION" << endl;
        }
      }
      else if (query.first == SmartMet::Spine::HTTP::ParsingStatus::FAILED)
      {
        ok = false;
        cout << "FAILED TO PARSE REQUEST STRING" << endl;
      }
      else
      {
        ok = false;
        cout << "PARSED REQUEST ONLY PARTIALLY" << endl;
      }

      // Remove timeout for this test
      alarm(0);

      if (!ok)
        put_file_contents(resultfile, "");

      cout << "DONE" << endl;
    }
    reactor->shutdown();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to run the tests");
  }
}

}  // namespace MyTest
}  // namespace SmartMet

void prelude(SmartMet::Spine::Reactor& reactor)
{
  auto handlers = reactor.getURIMap();
  while (handlers.find("/dali") == handlers.end())
  {
    sleep(1);
    handlers = reactor.getURIMap();
  }

  std::cout << std::endl
            << "Testing dali plugin" << std::endl
            << "===================" << std::endl;
}

void alarmhandler(int signal)
{
  std::cerr << std::endl
            << "Timeout: Test terminated because " << testtimeout
            << " seconds have passed. Test stuck in infinite loop?" << std::endl;
  exit(1);
}

int main(int argc, char* argv[])
try
{
  SmartMet::Spine::Options options;
  options.quiet = true;
  options.defaultlogging = false;
  options.configfile = "cnf/reactor.conf";

  if (!options.parse(argc, argv))
    exit(1);

  signal(SIGALRM, alarmhandler);

  // Set stdout to line buffered and stderr to unbuffered
  setvbuf(stdout, nullptr, _IOLBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);

  SmartMet::MyTest::test(options, prelude);

  return 0;
}
catch (...)
{
  Fmi::Exception ex(BCP, "Failed to run the tests", nullptr);
  ex.printError();
  return 1;
}
