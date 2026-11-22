#include "press/CentresLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "LonLatToXYTransformation.h"
#include "State.h"
#include "press/LocalExtrema.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include <ctpp2/CDT.hpp>
#include <gis/Box.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiMetTime.h>
#include <timeseries/ParameterFactory.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
const char* layer_name = "Centres layer";

std::string optionalString(const Json::Value& theJson, const char* theName)
{
  const auto& json = theJson[theName];
  if (json.isNull())
    return "";
  if (!json.isString())
    throw Fmi::Exception(BCP, std::string("Centres layer: '") + theName + "' must be a string");
  return json.asString();
}

// "high" or "low": a letter ('text') or a symbol, with a class
CentresLayer::Mark parseMark(Json::Value& theJson, const char* theName, const Config& theConfig)
{
  CentresLayer::Mark mark;
  if (theJson.isNull())
    return mark;

  const std::string name = theName;
  if (!theJson.isObject())
    throw Fmi::Exception(BCP, "Centres layer: '" + name + "' must be a JSON object");
  TableJson::checkKeys(theJson, {"text", "symbol", "scale", "class"}, name);

  const bool has_text = theJson.isMember("text");
  const bool has_symbol = theJson.isMember("symbol");
  if (has_text == has_symbol)
    throw Fmi::Exception(BCP,
                         "Centres layer: '" + name + "' needs exactly one of 'text', 'symbol'");

  mark.used = true;
  mark.css_class = optionalString(theJson, "class");
  if (has_text)
  {
    mark.text = optionalString(theJson, "text");
    if (!theJson["text"].isString())
      throw Fmi::Exception(BCP, "Centres layer: '" + name + ".text' must be a string");
  }
  else
  {
    if (!theJson["symbol"].isString() || theJson["symbol"].asString().empty())
      throw Fmi::Exception(BCP, "Centres layer: '" + name + ".symbol' must be a non-empty string");
    mark.symbol.type = "symbol";
    mark.symbol.css_class = mark.css_class;
    Json::Value sel(Json::objectValue);
    sel["symbol"] = theJson["symbol"];
    AttributeSelection selection;
    selection.init(sel, theConfig);
    mark.symbol.symbols.push_back(selection);
    if (theJson.isMember("scale"))
    {
      if (!theJson["scale"].isNumeric())
        throw Fmi::Exception(BCP, "Centres layer: '" + name + ".scale' must be a number");
      mark.symbol.scale = theJson["scale"].asDouble();
    }
  }
  return mark;
}

void addMark(CTPP::CDT& theGlobals,
             CTPP::CDT& theGroup,
             State& theState,
             const CentresLayer::Mark& theMark,
             const NumberFormat& theFormat,
             const CellContext& theContext,
             double theX,
             double theY,
             float theValue)
{
  if (theMark.text)
    theGroup["tags"].PushBack(text(theX, theY, theMark.css_class, *theMark.text));
  else
    addCell(theGlobals,
            theGroup,
            theState,
            theMark.symbol,
            theFormat,
            theContext,
            theX,
            theY,
            theValue);
}

void hashMark(std::size_t& theHash, const CentresLayer::Mark& theMark, const State& theState)
{
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.used));
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.text));
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.css_class));
  if (theMark.used && !theMark.text)
    hash_combine_cells(theHash, {theMark.symbol}, theState);
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void CentresLayer::init(Json::Value& theJson,
                        const State& theState,
                        const Config& theConfig,
                        const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "centres");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Centres-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "centres";

    if (paraminfo.parameter.empty())
      throw Fmi::Exception(BCP, "Centres layer: 'parameter' is required");
    param = static_cast<FmiParameterName>(
        TS::ParameterFactory::instance().parse(paraminfo.parameter).number());

    auto json = JsonTools::remove(theJson, "radius");
    if (!json.isNull())
    {
      if (!json.isIntegral() || json.asInt() < 1)
        throw Fmi::Exception(BCP, "Centres layer: 'radius' must be a positive integer");
      radius = json.asInt();
    }

    json = JsonTools::remove(theJson, "min_prominence");
    if (!json.isNull())
    {
      if (!json.isNumeric() || json.asDouble() < 0)
        throw Fmi::Exception(BCP, "Centres layer: 'min_prominence' must be a non-negative number");
      min_prominence = json.asDouble();
    }

    at = TableJson::parseAt(JsonTools::remove(theJson, "at"), layer_name);
    if (at.localtime == LocalTimeMode::Station)
      throw Fmi::Exception(BCP, "Centres layer: localtime 'station' is not supported");

    json = JsonTools::remove(theJson, "high");
    high = parseMark(json, "high", theConfig);
    json = JsonTools::remove(theJson, "low");
    low = parseMark(json, "low", theConfig);
    if (!high.used && !low.used)
      throw Fmi::Exception(BCP, "Centres layer: 'high' or 'low' is required");

    json = JsonTools::remove(theJson, "value");
    if (!json.isNull())
    {
      if (!json.isObject())
        throw Fmi::Exception(BCP, "Centres layer: 'value' must be a JSON object");
      TableJson::checkKeys(json, {"format", "dx", "dy", "class"}, "value");
      value.used = true;
      value.format_json = json["format"];
      value.format.init(value.format_json, nullptr);
      value.dx = TableJson::getDouble(json, "dx", 0);
      value.dy = TableJson::getDouble(json, "dy", 0);
      value.css_class = optionalString(json, "class");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void CentresLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    auto q = getModel(theState);
    if (!q)
      throw Fmi::Exception(BCP, "Centres layer: no querydata for the producer")
          .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");

    // No cells: the context only gives the language, time zone and product day
    const auto ctx = makeCellContext(*this, theState, q, layer_name, at.localtime, {}, {});

    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Centres layer: unable to set the first level in querydata");
    auto info = q->info();
    if (!info->IsGrid())
      throw Fmi::Exception(BCP, "Centres layer: the data is not gridded")
          .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");
    if (!info->Param(param))
      throw Fmi::Exception(BCP, "Centres layer: parameter not available in the data")
          .addParameter("parameter", paraminfo.parameter);

    // The grid at the 'at' time, no location involved
    const auto t =
        cellTime(ctx.product_day, at.day, at.hour, TableLocation{}, ctx.localtime, ctx.product_tz);

    // No data at the time: the layer draws nothing, the empty group is kept for the editor.
    // Grid convention: grid[i][j] = [x][y], the location index of a point is j * NX + i.
    NFmiDataMatrix<float> grid;
    std::vector<Extremum> extrema;
    if (info->Time(NFmiMetTime(t)))
    {
      grid = info->Values();
      extrema = findLocalExtrema(grid, radius, min_prominence);
    }

    // Update projection specs from querydata in case crs=data
    projection.update(q);
    const auto& box = projection.getBox();
    LonLatToXYTransformation transformation(projection);

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;
    NumberFormat fmt;
    fmt.init(value.format_json, page);

    addCss(theGlobals, theState);

    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, group_cdt, attrs);

    const auto nx = static_cast<unsigned long>(grid.NX());
    for (const auto& e : extrema)
    {
      const auto& mark = e.is_max ? high : low;
      if (!mark.used)
        continue;

      const auto lonlat = info->LatLon(static_cast<unsigned long>(e.j) * nx + e.i);
      double x = 0;
      double y = 0;
      if (!transformation.transform(lonlat.X(), lonlat.Y(), x, y))
        continue;
      // Centres outside the map are not drawn
      if (x < 0 || y < 0 || x > box.width() || y > box.height())
        continue;

      addMark(theGlobals, group_cdt, theState, mark, fmt, ctx, x, y, e.value);
      if (value.used)
        group_cdt["tags"].PushBack(
            text(x + value.dx, y + value.dy, value.css_class, format(e.value, fmt)));
    }

    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void CentresLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t CentresLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, getModelHashValueOrEmpty(theState));

    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(param)));
    Fmi::hash_combine(hash, Fmi::hash_value(radius));
    Fmi::hash_combine(hash, Fmi::hash_value(min_prominence));
    Fmi::hash_combine(hash, Fmi::hash_value(at.day));
    Fmi::hash_combine(hash, Fmi::hash_value(at.hour));
    Fmi::hash_combine(hash, Fmi::hash_value(at.localtime ? static_cast<int>(*at.localtime) : -1));
    hashMark(hash, high, theState);
    hashMark(hash, low, theState);
    Fmi::hash_combine(hash, Fmi::hash_value(value.used));
    Fmi::hash_combine(hash, value.format.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(value.dx));
    Fmi::hash_combine(hash, Fmi::hash_value(value.dy));
    Fmi::hash_combine(hash, Fmi::hash_value(value.css_class));
    if (theState.dayShift() != 0)
      Fmi::hash_combine(hash, Fmi::hash_value(theState.dayShift()));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Calculating hash_value for the layer failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
