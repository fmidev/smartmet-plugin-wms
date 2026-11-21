// ======================================================================
/*!
 * \brief Command line driver: SVG to CMYK PDF through the press colour pipeline
 *
 * Usage: press_cmyk_tool in.svg palette.json profile.icc out.pdf
 *
 * Renders the SVG to PDF with Giza (like the plugin does) and rewrites the RGB colours to
 * CMYK with the palette and ICC profile. Used for CMYK proofs of real press maps.
 */
// ======================================================================

#include "press/ColourConverter.h"
#include "press/PdfCmyk.h"
#include <giza/Svg.h>
#include <macgyver/Exception.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
std::string readFile(const std::string& name)
{
  std::ifstream in(name, std::ios::binary);
  if (!in)
    throw std::runtime_error("Cannot open " + name);
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}
}  // namespace

int main(int argc, char** argv)
{
  if (argc != 5)
  {
    std::cerr << "Usage: press_cmyk_tool in.svg palette.json profile.icc out.pdf\n";
    return 1;
  }

  try
  {
    using namespace SmartMet::Plugin::Dali::Press;

    ColourConverter converter(readFile(argv[2]), argv[3]);
    const auto pdf = Giza::Svg::topdf(readFile(argv[1]));
    const auto cmyk = pdfToCmyk(pdf, converter);

    std::ofstream out(argv[4], std::ios::binary);
    out.write(cmyk.data(), static_cast<std::streamsize>(cmyk.size()));
    if (!out)
      throw std::runtime_error(std::string("Cannot write ") + argv[4]);
  }
  catch (const std::exception& e)
  {
    std::cerr << "press_cmyk_tool: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
