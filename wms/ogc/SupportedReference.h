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
  SupportedReference(std::string p, const Fmi::BBox& b, bool e, bool g, bool nf = false)
      : proj(std::move(p)), bbox(b), enabled(e), geographic(g), north_first(nf)
  {
  }

  std::string proj;
  Fmi::BBox bbox;
  bool enabled = true;
  bool geographic = false;
  bool north_first = false;  // WMS 1.3.0 gives latitude or northing first (EPSG:4326, EPSG:3035)
};

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
