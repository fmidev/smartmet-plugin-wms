// ======================================================================
/*!
 * \brief CMYK palette and ICC based RGB to CMYK colour conversion
 *
 * Rules (in order): exact 8-bit palette hit, pure black as K only, neutral grey as K only,
 * otherwise an lcms2 transform sRGB -> ICC profile (relative colorimetric).
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// Components in the range 0...1
struct Cmyk
{
  double c = 0;
  double m = 0;
  double y = 0;
  double k = 0;
};

class ColourConverter
{
 public:
  // Palette: {"#rrggbb": [c, m, y, k], ...} with percentages 0-100. Throws on bad input.
  ColourConverter(const std::string& palette_json_text, const std::string& icc_profile_path);
  ~ColourConverter();

  ColourConverter(const ColourConverter&) = delete;
  ColourConverter& operator=(const ColourConverter&) = delete;

  // Thread safe after construction
  Cmyk convert(double r, double g, double b) const;
  Cmyk convertGray(double gray) const;

  // rgb: 3 bytes per pixel, cmyk: 4 bytes per pixel
  void convertPixels(const unsigned char* rgb, unsigned char* cmyk, std::size_t npixels) const;

 private:
  Cmyk convert8(int r, int g, int b) const;

  std::unordered_map<unsigned, Cmyk> itsPalette;  // key 0xrrggbb
  void* itsTransform = nullptr;                   // cmsHTRANSFORM
};
}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
