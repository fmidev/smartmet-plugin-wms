#pragma once

#include <gis/BBox.h>
#include <string>
#include <utility>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
// A WMS reference
struct SupportedReference
{
  SupportedReference(std::string p, const Fmi::BBox& b, bool e, bool g, bool ll = false)
      : proj(std::move(p)), bbox(b), enabled(e), geographic(g), latlon(ll)
  {
  }

  std::string proj;
  Fmi::BBox bbox;
  bool enabled = true;
  bool geographic = false;
  bool latlon = false;  // latitude,longitude axis order in WMS 1.3.0, as in EPSG:4326
};

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
