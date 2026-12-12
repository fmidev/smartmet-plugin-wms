#include "ColorPainter.h"
#include "JsonTools.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <cmath>

namespace SmartMet::Plugin::Dali
{
class State;
}  // namespace SmartMet::Plugin::Dali

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

ColorPainter::ColorPainter()
{
  try
  {
    // Data opacity
    opacity_land = 1.0;
    opacity_sea = 1.0;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Constructor failed!");
  }
}

ColorPainter::~ColorPainter() = default;

void ColorPainter::init(Json::Value &theJson, const State &/* theState */)
{
  try
  {
    if (theJson.isNull())
      return;

    JsonTools::remove_double(opacity_land, theJson, "data_opacity_land");
    JsonTools::remove_double(opacity_sea, theJson, "data_opacity_sea");

    // The opacities scale the alpha channel, which is converted to an unsigned integer
    for (const auto& [name, value] : {std::make_pair("data_opacity_land", opacity_land),
                                      std::make_pair("data_opacity_sea", opacity_sea)})
    {
      if (!std::isfinite(value) || value < 0)
        throw Fmi::Exception(BCP, "Data opacity must be a non-negative number")
            .addParameter(name, Fmi::to_string(value));
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}





std::size_t ColorPainter::hash_value(const State & /* theState */) const
{
  try
  {
    std::size_t hash = 0;
    Fmi::hash_combine(hash, Fmi::hash_value(opacity_land));
    Fmi::hash_combine(hash, Fmi::hash_value(opacity_sea));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}




}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
