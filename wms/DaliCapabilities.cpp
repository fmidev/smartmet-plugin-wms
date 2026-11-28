// ======================================================================
/*!
 * \brief JSON catalog endpoint for Dali products
 */
// ======================================================================

#include "DaliCapabilities.h"
#include "Config.h"
#include "Plugin.h"
#include "State.h"
#include "ogc/TimeDimension.h"
#include <boost/algorithm/string/join.hpp>
#include <engines/querydata/Engine.h>
#include <engines/querydata/Producer.h>
#include <engines/querydata/Q.h>
#include <engines/querydata/ValidTimeList.h>
#include <fmt/format.h>
#include <json/json.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/TimeFormatter.h>
#include <spine/HTTP.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Read a file fully into a string. Returns empty string on failure; errors are
// swallowed by the caller (a malformed product JSON should not break the catalog).

std::string slurp(const std::filesystem::path& thePath)
{
  std::ifstream in(thePath);
  if (!in)
    return {};
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

// Deep-copy a Json::Value stripping any attached comments. JsonCpp preserves
// comments from parsed input and re-emits them on write, which would leak
// // ... tails from product JSONs into our catalog and make it invalid JSON.

Json::Value strip_comments(const Json::Value& src)
{
  switch (src.type())
  {
    case Json::nullValue:
      return {};
    case Json::intValue:
      return Json::Value(src.asLargestInt());
    case Json::uintValue:
      return Json::Value(src.asLargestUInt());
    case Json::realValue:
      return Json::Value(src.asDouble());
    case Json::stringValue:
      return Json::Value(src.asString());
    case Json::booleanValue:
      return Json::Value(src.asBool());
    case Json::arrayValue:
    {
      Json::Value out(Json::arrayValue);
      for (const auto& e : src)
        out.append(strip_comments(e));
      return out;
    }
    case Json::objectValue:
    {
      Json::Value out(Json::objectValue);
      for (const auto& name : src.getMemberNames())
        out[name] = strip_comments(src[name]);
      return out;
    }
  }
  return {};
}

// Format a DateTime as ISO8601 UTC ("YYYY-MM-DDTHH:MM:SSZ"). Returns empty for NOT_A_DATE_TIME.

std::string to_iso(const Fmi::DateTime& t)
{
  if (t.is_not_a_date_time())
    return {};
  static const auto formatter =
      std::shared_ptr<Fmi::TimeFormatter>(Fmi::TimeFormatter::create("iso"));
  return formatter->format(t);
}

// ISO8601 duration of a timestep, for example PT5M or PT1H

std::string to_iso_duration(const Fmi::TimeDuration& step)
{
  const long secs = step.total_seconds();
  if (secs % 3600 == 0)
    return fmt::format("PT{}H", secs / 3600);
  if (secs % 60 == 0)
    return fmt::format("PT{}M", secs / 60);
  return fmt::format("PT{}S", secs);
}

// Format valid times as a comma separated list of ISO8601 start/end/step intervals and lone
// times, for example "...T112500/...T121000/PT5M,...T122500/...T131000/PT5M" when a radar frame
// is missing. Times which do not form even timesteps are listed one by one.

std::string format_times(const std::vector<Fmi::DateTime>& times)
{
  std::vector<std::string> parts;

  const auto intervals = OGC::make_intervals(times);
  if (intervals.empty())
  {
    parts.reserve(times.size());
    for (const auto& t : times)
      parts.push_back(to_iso(t));
  }
  else
  {
    parts.reserve(intervals.size());
    for (const auto& interval : intervals)
    {
      if (interval.startTime == interval.endTime)
        parts.push_back(to_iso(interval.startTime));
      else
        parts.push_back(fmt::format("{}/{}/{}",
                                    to_iso(interval.startTime),
                                    to_iso(interval.endTime),
                                    to_iso_duration(interval.resolution)));
    }
  }
  return boost::algorithm::join(parts, ",");
}

// The configuration of a producer given by its name or by one of its aliases. Unlike
// hasProducer() and get(), getProducerConfig() accepts only the actual name. Returned by
// value, since the engine returns the configuration by value.

Engine::Querydata::ProducerConfig producer_config(
    const Engine::Querydata::Engine& theQEngine, const Engine::Querydata::Producer& theProducer)
{
  for (const auto& producer : theQEngine.producers())
  {
    auto conf = theQEngine.getProducerConfig(producer);
    if (producer == theProducer || conf.aliases.count(theProducer) > 0)
      return conf;
  }
  throw Fmi::Exception(BCP, "Unknown querydata producer").addParameter("Producer", theProducer);
}

// The valid times of a producer as the WMS QueryDataLayer establishes them:
//  - lazy radar producers: from the engine's header-only catalogue, decoding no frames
//  - multifile producers: all valid times over all the files, no origin time
//  - other producers: the valid times of the latest origin time
// A multifile producer has one origin time per file, hence the producer configuration
// must be consulted instead of the list of origin times.

std::vector<Fmi::DateTime> producer_times(const Engine::Querydata::Engine& theQEngine,
                                          const Engine::Querydata::Producer& theProducer,
                                          Fmi::DateTime& theOriginTime)
{
  // origintimes() does not accept aliases either, hence the actual name is used throughout
  const auto conf = producer_config(theQEngine, theProducer);
  const auto& producer = conf.producer;

  std::shared_ptr<Engine::Querydata::ValidTimeList> validtimes;

  if (conf.islazy)
  {
    auto md = theQEngine.getRadarLayerMetaData(producer);
    if (md.valid)
      validtimes = md.validtimes;
  }

  // An empty lazy catalogue (before the first directory scan) falls back to the data itself
  if (!validtimes || validtimes->empty())
  {
    if (conf.ismultifile)
      validtimes = theQEngine.get(producer)->validTimes();
    else
    {
      auto origintimes = theQEngine.origintimes(producer);
      if (origintimes.empty())
        return {};
      theOriginTime = *origintimes.rbegin();
      validtimes = theQEngine.get(producer, theOriginTime)->validTimes();
    }
  }

  if (!validtimes)
    return {};
  return {validtimes->begin(), validtimes->end()};
}

// Produce a time JSON node from a producer, using the QEngine. The node has
// "default" (latest valid time), "origintime" for non-multifile producers and
// "values" (comma-separated ISO8601 start/end/step intervals and times).
// Returns Json::nullValue if the producer is unknown or has no times.

Json::Value time_node(const Engine::Querydata::Engine& theQEngine,
                      const Engine::Querydata::Producer& theProducer)
{
  try
  {
    if (!theQEngine.hasProducer(theProducer))
      return Json::nullValue;

    Fmi::DateTime origintime = Fmi::DateTime::NOT_A_DATE_TIME;
    const auto times = producer_times(theQEngine, theProducer, origintime);

    if (times.empty())
      return Json::nullValue;

    Json::Value node;
    node["default"] = to_iso(times.back());
    if (!origintime.is_not_a_date_time())
      node["origintime"] = to_iso(origintime);
    node["values"] = format_times(times);
    return node;
  }
  catch (...)
  {
    // A producer lookup failure must not fail the whole catalog.
    return Json::nullValue;
  }
}

// The catalog path of a product: the customer followed by the components of the relative name
Json::Value product_path_array(const std::string& theCustomer, const std::string& theRelative)
{
  Json::Value path(Json::arrayValue);
  path.append(theCustomer);
  std::string remaining = theRelative;
  while (true)
  {
    auto slash = remaining.find('/');
    if (slash == std::string::npos)
    {
      path.append(remaining);
      break;
    }
    path.append(remaining.substr(0, slash));
    remaining = remaining.substr(slash + 1);
  }
  return path;
}

// Copy the projection settings to the entry, and use projection.xsize/ysize as the
// image size if top-level width/height are absent.
void add_projection_info(const Json::Value& proj, Json::Value& entry, Json::Value& image)
{
  Json::Value projection(Json::objectValue);
  for (const auto& key :
       {"crs", "bboxcrs", "xsize", "ysize", "x1", "y1", "x2", "y2", "cx", "cy", "resolution"})
  {
    if (proj.isMember(key))
      projection[key] = strip_comments(proj[key]);
  }
  if (!projection.empty())
    entry["projection"] = projection;

  // Fall back to projection.xsize/ysize if top-level width/height are absent.
  if (!image.isMember("width") && proj.isMember("xsize"))
    image["width"] = strip_comments(proj["xsize"]);
  if (!image.isMember("height") && proj.isMember("ysize"))
    image["height"] = strip_comments(proj["ysize"]);
}

// Parse a product JSON file (raw, no reference expansion) and build a catalog entry.
// 'theRelative' is the product name relative to the customer's products/ directory,
// without the .json extension, e.g. "aurausmalli/roadcondition".

Json::Value product_entry(const std::filesystem::path& theFile,
                          const std::string& theCustomer,
                          const std::string& theRelative,
                          const Engine::Querydata::Engine& theQEngine)
{
  Json::Value entry;
  entry["name"] = theRelative;
  entry["path"] = product_path_array(theCustomer, theRelative);

  const std::string text = slurp(theFile);
  if (text.empty())
  {
    entry["error"] = "unreadable";
    return entry;
  }

  Json::CharReaderBuilder rb;
  Json::Value json;
  std::string errors;
  std::unique_ptr<Json::CharReader> reader(rb.newCharReader());
  if (!reader->parse(text.data(), text.data() + text.size(), &json, &errors))
  {
    entry["error"] = "parse_error";
    return entry;
  }

  // Pass through strictly user-visible metadata. We do not resolve "json:"
  // references here — a catalog entry only needs the top-level product fields.
  // Copies go through strip_comments() so that "// ..." tails in product JSONs
  // don't leak into the catalog and break JSON parsers.
  if (json.isMember("title"))
    entry["title"] = strip_comments(json["title"]);
  if (json.isMember("abstract"))
    entry["abstract"] = strip_comments(json["abstract"]);

  std::string producer;
  if (json.isMember("producer") && json["producer"].isString())
  {
    producer = json["producer"].asString();
    entry["producer"] = producer;
  }

  if (json.isMember("source"))
    entry["source"] = strip_comments(json["source"]);

  // Output image dimensions. Dali products may specify them at product level or
  // inside projection.xsize/ysize (the latter is the actual raster size; the
  // former is the full SVG canvas including chrome). We expose both when useful.
  Json::Value image(Json::objectValue);
  if (json.isMember("width") && json["width"].isIntegral())
    image["width"] = strip_comments(json["width"]);
  if (json.isMember("height") && json["height"].isIntegral())
    image["height"] = strip_comments(json["height"]);

  if (json.isMember("projection") && json["projection"].isObject())
    add_projection_info(json["projection"], entry, image);

  // Default output type is SVG (matches daliQuery default) but most browser
  // consumers will pass &type=png explicitly.
  if (json.isMember("type"))
    image["format"] = strip_comments(json["type"]);
  if (!image.empty())
    entry["image"] = image;

  // Time dimension from the Querydata engine if the producer is known.
  if (!producer.empty())
  {
    auto tn = time_node(theQEngine, producer);
    if (!tn.isNull())
      entry["time"] = tn;
  }

  // URL template clients can expand. Keep type parameterless so clients pick.
  entry["url_template"] =
      fmt::format("/dali?customer={}&product={}&time={{time}}", theCustomer, theRelative);

  return entry;
}

// Catalog entries of all products of a customer, sorted by file name
Json::Value customer_products(const std::filesystem::path& products_root,
                              const std::string& customer,
                              const Engine::Querydata::Engine& theQEngine)
{
  // Collect and sort .json paths under products/ so output order is stable.
  std::vector<std::filesystem::path> product_files;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(products_root))
  {
    if (entry.is_regular_file() && entry.path().extension() == ".json")
      product_files.push_back(entry.path());
  }
  std::sort(product_files.begin(), product_files.end());

  Json::Value products(Json::arrayValue);
  for (const auto& product_path : product_files)
  {
    // Relative path without .json -> product name (e.g. "aurausmalli/roadcondition").
    auto rel = std::filesystem::relative(product_path, products_root);
    std::string relname = rel.generic_string();
    if (relname.size() > 5 && relname.substr(relname.size() - 5) == ".json")
      relname.resize(relname.size() - 5);

    try
    {
      products.append(product_entry(product_path, customer, relname, theQEngine));
    }
    catch (...)
    {
      // Per-product failures must not abort the catalog.
      Json::Value err;
      err["name"] = relname;
      err["error"] = "exception";
      products.append(err);
    }
  }
  return products;
}

}  // namespace

DaliCapabilities::DaliCapabilities(const Plugin& thePlugin) : itsPlugin(thePlugin) {}

std::string DaliCapabilities::generate(const Spine::HTTP::Request& theRequest,
                                       const State& theState) const
{
  try
  {
    const auto& config = itsPlugin.getConfig();
    const std::string root = config.rootDirectory(false);  // Dali = !wms
    const std::filesystem::path customers_root(root + "/customers");

    // Optional customer filter. If absent, list all customers.
    const auto customer_param = theRequest.getParameter("customer");

    Json::Value out(Json::objectValue);
    out["service"] = "Dali";
    out["version"] = "1.0.0";

    Json::Value customers(Json::arrayValue);

    if (!std::filesystem::exists(customers_root) ||
        !std::filesystem::is_directory(customers_root))
    {
      out["customers"] = customers;  // empty
      Json::StreamWriterBuilder wb;
      wb["indentation"] = "  ";
      return Json::writeString(wb, out);
    }

    // Sort customer directories so the catalog is deterministic across runs
    // (std::filesystem::directory_iterator gives no order guarantee).
    std::vector<std::filesystem::path> customer_dirs;
    for (const auto& customer_dir : std::filesystem::directory_iterator(customers_root))
    {
      if (customer_dir.is_directory())
        customer_dirs.push_back(customer_dir.path());
    }
    std::sort(customer_dirs.begin(), customer_dirs.end());

    for (const auto& customer_path : customer_dirs)
    {
      const std::string customer = customer_path.filename().string();
      if (customer_param && !customer_param->empty() && *customer_param != customer)
        continue;

      const std::filesystem::path products_root = customer_path / "products";
      if (!std::filesystem::exists(products_root))
        continue;

      Json::Value products = customer_products(products_root, customer, itsPlugin.getQEngine());

      Json::Value c;
      c["name"] = customer;
      c["products"] = products;
      customers.append(c);
    }

    out["customers"] = customers;

    theState.updateExpirationTime(Fmi::SecondClock::universal_time() + Fmi::Seconds(60));

    Json::StreamWriterBuilder wb;
    wb["indentation"] = "  ";
    return Json::writeString(wb, out);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Dali GetCapabilities generation failed");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
