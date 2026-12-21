#include "Map.h"
#include "JsonTools.h"
#include <gis/Box.h>
#include <gis/GeometryAmalgamator.h>
#include <gis/GeometrySimplifier.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <cmath>
#include <optional>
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
Fmi::GeometryAmalgamator::Unit amalgamator_unit(JsonTools::QuantityUnit theUnit)
{
  switch (theUnit)
  {
    case JsonTools::QuantityUnit::None:
      return Fmi::GeometryAmalgamator::Unit::Coordinate;
    case JsonTools::QuantityUnit::Metre:
      return Fmi::GeometryAmalgamator::Unit::Metre;
    case JsonTools::QuantityUnit::Degree:
      return Fmi::GeometryAmalgamator::Unit::Degree;
  }
  return Fmi::GeometryAmalgamator::Unit::Coordinate;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Map::init(Json::Value& theJson, const Config& /* theConfig */)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Map JSON is not map");

    // Iterate through all the members

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      Json::Value& json = theJson[name];

      if (name == "lines")
        lines = json.asBool();
      else if (name == "pgname")
        options.pgname = json.asString();
      else if (name == "schema")
        options.schema = json.asString();
      else if (name == "table")
        options.table = json.asString();
      else if (name == "where")
        options.where = json.asString();
      else if (name == "mindistance")
        options.mindistance = JsonTools::parse_length_km(json, name);
      else if (name == "minarea")
        options.minarea = JsonTools::parse_area_km2(json, name);
      else if (name == "amalgamation_length")
      {
        const auto q = JsonTools::parse_length(json, name);
        options.amalgamator.lengthLimit(q.value, amalgamator_unit(q.unit));
      }
      else if (name == "amalgamation_area")
      {
        const auto q = JsonTools::parse_area(json, name);
        options.amalgamator.areaLimit(q.value, amalgamator_unit(q.unit));
      }
      else if (name == "amalgamation_mainland_area")
        options.amalgamator.mainlandArea(JsonTools::parse_area_km2(json, name));
      else if (name == "amalgamation_mainland_amalgamate")
        options.amalgamator.mainlandAmalgamate(json.asBool());
      else if (name == "simplifier")
      {
        const auto value = json.asString();
        if (value == "visvalingam_whyatt")
          options.simplifier.type(Fmi::GeometrySimplifier::Type::VisvalingamWhyatt);
        else if (value == "none")
          options.simplifier.type(Fmi::GeometrySimplifier::Type::None);
        else
          throw Fmi::Exception(
              BCP,
              "Unknown map simplifier '" + value + "'; expected 'visvalingam_whyatt' or 'none'");
      }
      else if (name == "tolerance")
      {
        tolerance_px = json.asDouble();
        options.simplifier.tolerance(tolerance_px);
      }
      else if (name == "coverage")
      {
        if (!json.isBool())
          throw Fmi::Exception(BCP, "Map setting 'coverage' must be true or false");
        coverage = json.asBool();
      }
      else
        throw Fmi::Exception(BCP, "Map does not have a setting named '" + name + "'");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Map::hash_value(const State& /* theState */) const
{
  try
  {
    auto hash = Fmi::hash_value(lines);

    // TODO(mheiskan): Should we add hash_value to Gis::MapOptions??
    Fmi::hash_combine(hash, Fmi::hash_value(options.pgname));
    Fmi::hash_combine(hash, Fmi::hash_value(options.schema));
    Fmi::hash_combine(hash, Fmi::hash_value(options.table));
    Fmi::hash_combine(hash, Fmi::hash_value(options.where));
    Fmi::hash_combine(hash, Fmi::hash_value(options.minarea));
    Fmi::hash_combine(hash, Fmi::hash_value(options.mindistance));
    Fmi::hash_combine(hash, options.amalgamator.hash_value());
    Fmi::hash_combine(hash, options.simplifier.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(coverage));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The options of a request drawn in the box
 */
// ----------------------------------------------------------------------

Engine::Gis::MapOptions Map::optionsFor(const Fmi::Box& theBox) const
{
  try
  {
    auto out = options;
    if (coverage)
    {
      // One pixel in the CRS units of the box, as GeometrySimplifier::bbox() measures it
      double x1 = 0;
      double y1 = 0;
      double x2 = 1;
      double y2 = 0;
      theBox.itransform(x1, y1);
      theBox.itransform(x2, y2);
      const double pixel = std::hypot(x2 - x1, y2 - y1);
      out.simplifier.type(Fmi::GeometrySimplifier::Type::None);
      // rounded so that the boxes of one block (the map's, the clip box of its masks) share one
      // cache entry
      if (tolerance_px > 0)
        out.coverage = std::round(tolerance_px * pixel * 1e6) / 1e6;
    }
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Map::convertTolerance(const Fmi::Box& theBox)
{
  try
  {
    if (coverage)
      options = optionsFor(theBox);
    else
      options.simplifier.bbox(theBox);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
