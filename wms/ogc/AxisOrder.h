#pragma once

#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
// True if the first axis of the reference points north: EPSG defines for example EPSG:4326
// latitude first and EPSG:3035 northing first. WMS 1.3.0, WMTS and OGC API Tiles give the
// coordinates in this axis order. Only "EPSG:<code>" references can be such, for example CRS:84
// and the references defined with PROJ strings are easting or longitude first.
bool is_north_first(const std::string& theCRS);

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
