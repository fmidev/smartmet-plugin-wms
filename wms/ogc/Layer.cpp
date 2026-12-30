#include "Layer.h"
#include "../CaseInsensitiveComparator.h"
#include "../Config.h"
#include "../Text.h"
#include "../TextUtility.h"
#include "ElevationDimension.h"
#include "IntervalDimension.h"
#include "LayerConfig.h"
#include "LayerStyle.h"
#include "LegendGraphicInfo.h"
#include "LegendGraphicSettings.h"
#include "MemberDimension.h"
#include "StyleSelection.h"
#include "SupportedReference.h"
#include "TimeDimension.h"
#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/split.hpp>
#include <fmt/format.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <json/reader.h>
#include <macgyver/Exception.h>
#include <macgyver/FileSystem.h>
#include <macgyver/StringConversion.h>
#include <spine/HTTP.h>
#include <spine/Json.h>
#include <spine/JsonCache.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <libconfig.h++>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
using WMS::CaseInsensitiveComparator;
namespace
{
Json::CharReaderBuilder charreaderbuilder;

std::string get_symbol_translation(const LegendGraphicSymbol& symbolSettings,
                                   const std::string& language,
                                   const std::string& defaultValue)
{
  if (symbolSettings.translations.find(language) != symbolSettings.translations.end())
    return symbolSettings.translations.at(language);

  return defaultValue;
}

std::string get_legend_title_string(const LegendGraphicParameter& parameterSettings,
                                    const std::string& language)
{
  // 1) If hide_title == true return empty string
  if (parameterSettings.hide_title)
    return {};

  // 2) Return translation if exists
  if (parameterSettings.translations.find(language) != parameterSettings.translations.end())
    return parameterSettings.translations.at(language);

  // 3) Return name given in parameter settings (wms - or product configuration file)
  if (!parameterSettings.given_name.empty())
    return parameterSettings.given_name;

  // 4) Return data_name by default
  return parameterSettings.data_name;
}

// wms.longitude must be in range [-180...180] inclusive
double clamp_longitude(double lon)
{
  lon = fmod(lon, 360);
  if (lon < -180)
    lon += 360;
  else if (lon > 180)
    lon -= 360;
  return lon;
}

// Set the longitude range of an EX_GeographicBoundingBox. Wrapping the edges separately into
// [-180...180] would turn for example 0...359.9 into 0...-0.1 and 180.000001 into -179.999999,
// hence ranges spanning the globe or crossing the antimeridian are given as -180...180.
void set_longitude_range(CTPP::CDT& theBBox, double theWest, double theEast)
{
  double west = clamp_longitude(theWest);
  double east = clamp_longitude(theEast);
  if (theEast - theWest >= 360 - 1e-6 || east < west)
  {
    west = -180;
    east = 180;
  }
  theBBox["west_bound_longitude"] = west;
  theBBox["east_bound_longitude"] = east;
}

// wms.latitude must be in range [-90...90] inclusive
double clamp_latitude(double lat)
{
  lat = fmod(lat, 180);
  if (lat < -90)
    lat += 180;
  else if (lat > 90)
    lat -= 180;
  return lat;
}

void add_attributes(Json::Value& json, const LegendGraphicInfoItem& lgi)
{
  Json::Value attributes = lgi.asJsonValue("attributes");
  if (!attributes.isNull())
    json["attributes"] = attributes;
}

void add_symbol_name(Json::Value& json,
                     const LegendGraphicSettings& lgs,
                     const LegendGraphicInfoItem& lgi,
                     const std::string& language)
{
  std::string name = lgi.asString("lolimit") + "..." + lgi.asString("hilimit");

  if (name.length() == 3)
  {
    std::string symbolName = lgi.asString("symbol");
    if (!symbolName.empty() && lgs.parameters.find(symbolName) != lgs.parameters.end())
    {
      name = lgs.parameters.at(symbolName).given_name;
    }
    else
    {
      std::string translation = symbolName;
      if (lgs.symbols.find(symbolName) != lgs.symbols.end())
        translation = get_symbol_translation(lgs.symbols.at(symbolName), language, symbolName);
      name = translation;
    }
  }

  json = Json::Value(name);
}

Json::Value process_symbol_group_json(const Json::Value& jsonTemplate,
                                      const LegendGraphicSettings& lgs,
                                      const LegendGraphicInfo& legendGraphicInfo,
                                      const std::string& language,
                                      unsigned int xpos,
                                      unsigned int ypos,
                                      unsigned int /* uniqueId */)
{
  Json::Value legendTemplate = jsonTemplate;
  // Take a copy of template, remove layers and add them again with actual values
  Json::Value ret = jsonTemplate;
  ret.removeMember("layers");
  ret["layers"] = Json::Value();
  Json::Value& layers = ret["layers"];

  unsigned int symbol_xpos = xpos + *lgs.layout.legend_xoffset + 10;
  unsigned int symbol_ypos = ypos + *lgs.layout.legend_yoffset;
  unsigned int header_ypos = ypos + *lgs.layout.param_name_yoffset;
  unsigned int header_xpos = xpos + *lgs.layout.param_name_xoffset;

  for (const auto& lgi : legendGraphicInfo)
  {
    std::string symbolName = lgi.asString("symbol");

    // Some symbols need not to be shown in legend graphs, for example logos
    if (lgs.symbolsToIgnore.find(symbolName) != lgs.symbolsToIgnore.end())
      continue;

    // Handling individual symbols
    Json::Value& xPosJson = legendTemplate["x"];
    Json::Value& layersJson = legendTemplate["layers"];
    Json::Value& symbolLayerJson = layersJson[layersJson.size() - 2];
    Json::Value& textLayerJson = layersJson[layersJson.size() - 1];

    bool firstSymbol = (xPosJson.asInt() == 99999);
    // Add header before first symbol
    if (firstSymbol)
    {
      Json::Value& yPosJson = legendTemplate["y"];
      xPosJson = Json::Value(symbol_xpos);
      yPosJson = Json::Value(symbol_ypos);
      Json::Value& headerLayerJson = layersJson[0];
      Json::Value& cdataJson = headerLayerJson["cdata"];
      std::string parameterName = lgi.asString("parameter_name");
      if (lgs.parameters.find(parameterName) != lgs.parameters.end())
        parameterName = get_legend_title_string(lgs.parameters.at(parameterName), language);

      cdataJson = Json::Value(parameterName);
      Json::Value& attributesHeaderJson = headerLayerJson["attributes"];
      Json::Value& xPosHeaderJson = attributesHeaderJson["x"];
      Json::Value& yPosHeaderJson = attributesHeaderJson["y"];
      xPosHeaderJson = Json::Value(header_xpos);
      yPosHeaderJson = Json::Value(header_ypos);

      layers.append(headerLayerJson);
    }
    Json::Value& symbolJson = symbolLayerJson["symbol"];
    symbolJson = Json::Value(lgi.asString("symbol"));
    Json::Value& positionsJson = symbolLayerJson["positions"];
    Json::Value& xPosSymbolJson = positionsJson["x"];
    Json::Value& yPosSymbolJson = positionsJson["y"];
    xPosSymbolJson = Json::Value(symbol_xpos);
    yPosSymbolJson = Json::Value(symbol_ypos - 5);

    Json::Value& cdataTextJson = textLayerJson["cdata"];

    add_attributes(symbolLayerJson, lgi);
    add_symbol_name(cdataTextJson, lgs, lgi, language);

    Json::Value& attributesTextJson = textLayerJson["attributes"];
    Json::Value& xPosSymbolTextJson = attributesTextJson["x"];
    Json::Value& yPosSymbolTextJson = attributesTextJson["y"];
    xPosSymbolTextJson = Json::Value(symbol_xpos + *lgs.layout.symbol_text_xoffset);
    yPosSymbolTextJson = Json::Value(symbol_ypos + *lgs.layout.symbol_text_yoffset);
    layers.append(symbolLayerJson);
    layers.append(textLayerJson);

    symbol_ypos += *lgs.layout.symbol_group_y_padding;
  }

  return ret;
}

// Shift the x and y members of the JSON object by the given amounts, if they are present
void shift_xy(Json::Value& json, unsigned int xpos, unsigned int ypos)
{
  Json::Value nulljson;
  Json::Value& xposJson = (json.isMember("x") ? json["x"] : nulljson);
  Json::Value& yposJson = (json.isMember("y") ? json["y"] : nulljson);
  if (!xposJson.isNull())
    xposJson = Json::Value(xpos + xposJson.asInt());
  if (!yposJson.isNull())
    yposJson = Json::Value(ypos + yposJson.asInt());
}

Json::Value set_legend_position(const Json::Value& jsonTemplate,
                                unsigned int xpos,
                                unsigned int ypos)
{
  Json::Value nulljson;
  Json::Value legendJson = jsonTemplate;

  // replace all x- and y-variables in layers- and layers.attribute blocks
  Json::Value& layersJson = (legendJson.isMember("layers") ? legendJson["layers"] : nulljson);
  if (!layersJson.isNull() && layersJson.isArray())
  {
    for (auto& layerJson : layersJson)
    {
      if (layerJson.isNull())
        continue;

      shift_xy(layerJson, xpos, ypos);

      Json::Value& attributesJson =
          (layerJson.isMember("attributes") ? layerJson["attributes"] : nulljson);
      if (!attributesJson.isNull())
        shift_xy(attributesJson, xpos, ypos);
    }
  }

  return legendJson;
}

void get_legend_dimension(const Json::Value& json,
                          const std::string& blockName,
                          unsigned int& xpos,
                          unsigned int& ypos)
{
  Json::Value nulljson;

  auto xposYposJson = json.get(blockName, nulljson);
  unsigned int textLen = 0;
  auto cdataJson = json.get("cdata", nulljson);
  if (!cdataJson.isNull())
  {
    Dali::text_dimension_t tdim =
        Dali::getTextDimension(cdataJson.asString(), Dali::text_style_t());
    textLen = tdim.width;
  }

  if (!xposYposJson.isNull())
  {
    auto XJson = xposYposJson.get("x", nulljson);
    if (!XJson.isNull())
    {
      unsigned int x = XJson.asInt();
      xpos = std::max(x + textLen, xpos);
    }
    auto YJson = xposYposJson.get("y", nulljson);
    if (!YJson.isNull())
    {
      unsigned int y = YJson.asInt();
      ypos = std::max(y, ypos);
    }
  }
}

// Set the css and class of a template sublayer from the legend graphic info
void process_template_sublayer(Json::Value& subLayerJson, const LegendGraphicInfoItem& lgi)
{
  Json::Value nulljson;

  Json::Value& cssJson = (subLayerJson.isMember("css") ? subLayerJson["css"] : nulljson);

  if (!cssJson.isNull())
    cssJson = lgi.asJsonValue("css");

  Json::Value& attributesJson =
      (subLayerJson.isMember("attributes") ? subLayerJson["attributes"] : nulljson);

  if (!attributesJson.isNull())
  {
    Json::Value& classJson =
        (attributesJson.isMember("class") ? attributesJson["class"] : nulljson);

    if (!classJson.isNull())
      classJson = lgi.asJsonValue("class");
  }
}

// Set the isobands, css, id and sublayer settings of a template layer from the legend
// graphic info
void process_template_layer(Json::Value& layerJson,
                            const std::string& legendId,
                            const LegendGraphicInfoItem& lgi)
{
  Json::Value nulljson;

  Json::Value& isobandsJson = (layerJson.isMember("isobands") ? layerJson["isobands"] : nulljson);
  if (!isobandsJson.isNull() && lgi.exists("isobands"))
    isobandsJson = lgi.asJsonValue("isobands");

  Json::Value& layerCssJson = (layerJson.isMember("css") ? layerJson["css"] : nulljson);

  if (!layerCssJson.isNull())
    layerCssJson = lgi.asJsonValue("css");

  Json::Value& symbolsJson = (layerJson.isMember("symbols") ? layerJson["symbols"] : nulljson);
  if (!symbolsJson.isNull())
  {
    Json::Value& symbolsCssJson = (symbolsJson.isMember("css") ? symbolsJson["css"] : nulljson);
    if (!symbolsCssJson.isNull() && lgi.exists("css"))
      symbolsCssJson = lgi.asJsonValue("css");
  }

  Json::Value& attributesJson =
      (layerJson.isMember("attributes") ? layerJson["attributes"] : nulljson);
  if (!attributesJson.isNull())
  {
    Json::Value& idJson = attributesJson["id"];
    if (!idJson.isNull())
    {
      idJson = Json::Value(legendId);
    }
  }

  Json::Value& subLayersJson = (layerJson.isMember("layers") ? layerJson["layers"] : nulljson);
  for (auto& subLayerJson : subLayersJson)
  {
    if (!subLayerJson.isNull())
      process_template_sublayer(subLayerJson, lgi);
  }
}

void process_template_layers(Json::Value& layersJson,
                             const std::string& legendId,
                             const LegendGraphicInfoItem& lgi)
{
  if (!layersJson.isNull() && layersJson.isArray())
  {
    for (auto& layerJson : layersJson)
    {
      if (!layerJson.isNull())
        process_template_layer(layerJson, legendId, lgi);
    }
  }
}

// Update the header or the unit text layer of an isoband legend
void update_isoband_legend_layer(Json::Value& layerJson,
                                 const std::string& legendHeader,
                                 const std::string& unit,
                                 const LegendGraphicSettings& lgs,
                                 unsigned int xpos,
                                 unsigned int ypos)
{
  Json::Value& cdataJson = layerJson["cdata"];
  if (!cdataJson.isNull())
  {
    bool isHeader = (cdataJson.asString() == "isoband_header");
    Json::Value& attributesJson = layerJson["attributes"];
    if (isHeader)
    {
      cdataJson = Json::Value(legendHeader);
      Json::Value& headerXPosJson = attributesJson["x"];
      headerXPosJson = Json::Value(xpos + *lgs.layout.param_name_xoffset);
      Json::Value& headerYPosJson = attributesJson["y"];
      headerYPosJson = Json::Value(ypos + *lgs.layout.param_name_yoffset);
    }
    else
    {
      cdataJson = Json::Value(unit);
      Json::Value& headerXPosJson = attributesJson["x"];
      headerXPosJson = Json::Value(xpos + *lgs.layout.param_unit_xoffset);
      Json::Value& headerYPosJson = attributesJson["y"];
      headerYPosJson = Json::Value(ypos + *lgs.layout.param_unit_yoffset);
    }
  }
}

// Update an isoband legend
void update_isoband_legend(Json::Value& legendJson,
                           const std::string& legendId,
                           const std::string& legendHeader,
                           const std::string& unit,
                           const LegendGraphicSettings& lgs,
                           const LegendGraphicInfoItem& lgi,
                           unsigned int xpos,
                           unsigned int ypos)
{
  Json::Value& isobandsJson = legendJson["isobands"];
  isobandsJson = lgi.asJsonValue("isobands");
  Json::Value& symbolsJson = legendJson["symbols"];
  Json::Value& cssJson = symbolsJson["css"];
  Json::Value& idJson = symbolsJson["symbol"];
  cssJson = lgi.asJsonValue("css");
  idJson = Json::Value(legendId);

  Json::Value& layersJson = legendJson["layers"];
  if (!layersJson.isNull() && layersJson.isArray())
  {
    for (auto& layerJson : layersJson)
    {
      if (!layerJson.isNull())
      {
        update_isoband_legend_layer(layerJson, legendHeader, unit, lgs, xpos, ypos);
      }
    }
  }
}

// Update an isoline legend
void update_isoline_legend(Json::Value& legendJson,
                           const std::string& legendId,
                           const std::string& legendHeader,
                           const LegendGraphicSettings& lgs,
                           unsigned int xpos,
                           unsigned int ypos)
{
  Json::Value& layersJson = legendJson["layers"];
  if (!layersJson.isNull() && layersJson.isArray())
  {
    for (auto& layerJson : layersJson)
    {
      if (!layerJson.isNull())
      {
        Json::Value& symbolJson = layerJson["symbol"];
        if (!symbolJson.isNull())
          symbolJson = Json::Value(legendId);
        Json::Value& positionsJson = layerJson["positions"];

        if (!positionsJson.isNull())
        {
          Json::Value& xPosJson = positionsJson["x"];
          Json::Value& yPosJson = positionsJson["y"];
          xPosJson = Json::Value(xpos + *lgs.layout.legend_xoffset);
          yPosJson = Json::Value(ypos + *lgs.layout.legend_yoffset - 5);
        }
        Json::Value& cdataJson = layerJson["cdata"];

        if (!cdataJson.isNull())
        {
          // cdataJson = Json::Value(legendHeader + " isoline"); // no translations for isoline!
          cdataJson = Json::Value(legendHeader);
          Json::Value& attributesJson = layerJson["attributes"];
          if (!attributesJson.isNull())
          {
            Json::Value& xPosJson = attributesJson["x"];
            Json::Value& yPosJson = attributesJson["y"];
            xPosJson = Json::Value(xpos + *lgs.layout.param_name_xoffset);
            yPosJson = Json::Value(ypos + *lgs.layout.param_name_yoffset);
          }
        }
      }
    }
  }
}

// Update a symbol legend
void update_symbol_legend(Json::Value& legendJson,
                          const std::string& parameterName,
                          const LegendGraphicSettings& lgs,
                          const LegendGraphicInfoItem& lgi,
                          unsigned int xpos,
                          unsigned int ypos)
{
  Json::Value& yPosLegendJson = legendJson["y"];
  Json::Value& xPosLegendJson = legendJson["x"];
  xPosLegendJson = Json::Value(xpos);
  yPosLegendJson = Json::Value(ypos);
  Json::Value& layersJson = legendJson["layers"];
  Json::Value& headerLayerJson = layersJson[0];
  Json::Value& cdataJson = headerLayerJson["cdata"];
  cdataJson = Json::Value(parameterName);
  Json::Value& attributesHeaderJson = headerLayerJson["attributes"];
  Json::Value& xPosHeaderJson = attributesHeaderJson["x"];
  Json::Value& yPosHeaderJson = attributesHeaderJson["y"];
  xPosHeaderJson = Json::Value(xpos);
  yPosHeaderJson = Json::Value(ypos);

  Json::Value& symbolLayerJson = layersJson[1];
  Json::Value& textLayerJson = layersJson[2];
  Json::Value& symbolJson = symbolLayerJson["symbol"];
  symbolJson = lgi.asJsonValue("symbol");
  Json::Value& positionsJson = symbolLayerJson["positions"];
  Json::Value& xPosSymbolJson = positionsJson["x"];
  Json::Value& yPosSymbolJson = positionsJson["y"];
  unsigned int symbol_xpos = (xpos + *lgs.layout.legend_xoffset);
  unsigned int symbol_ypos = (ypos + *lgs.layout.legend_yoffset);
  xPosSymbolJson = Json::Value(symbol_xpos);
  yPosSymbolJson = Json::Value(symbol_ypos);

  Json::Value& cdataTextJson = textLayerJson["cdata"];
  cdataTextJson = lgi.asJsonValue("symbol");

  Json::Value& attributesTextJson = textLayerJson["attributes"];
  Json::Value& xPosSymbolTextJson = attributesTextJson["x"];
  Json::Value& yPosSymbolTextJson = attributesTextJson["y"];
  xPosSymbolTextJson = Json::Value(symbol_xpos + *lgs.layout.symbol_text_xoffset);
  yPosSymbolTextJson = Json::Value(symbol_ypos + *lgs.layout.symbol_text_yoffset);
}

Json::Value process_legend_json(const Json::Value& jsonTemplate,
                                const std::string& legendType,
                                const std::string& parameterName,
                                bool isGenericTemplate,
                                const std::string& legendHeader,
                                const std::string& unit,
                                const LegendGraphicSettings& lgs,
                                const LegendGraphicInfoItem& lgi,
                                unsigned int xpos,
                                unsigned int ypos,
                                unsigned int uniqueId)
{
  Json::Value nulljson;
  Json::Value legendJson = jsonTemplate;
  std::string legendId = (legendType + "_" + parameterName + "_" + Fmi::to_string(uniqueId));

  // If legend is parameter-specific, update layers and position-variables
  if (!isGenericTemplate)
  {
    Json::Value& layersJson = (legendJson.isMember("layers") ? legendJson["layers"] : nulljson);
    process_template_layers(layersJson, legendId, lgi);
    return set_legend_position(legendJson, xpos, ypos);
  }

  // Update definitions
  auto json = legendJson.get("defs", nulljson);
  if (!json.isNull())
  {
    Json::Value& defsJson = legendJson["defs"];
    Json::Value& layersJson = (defsJson.isMember("layers") ? defsJson["layers"] : nulljson);
    process_template_layers(layersJson, legendId, lgi);
  }
  Json::Value& xposJson = legendJson["x"];
  Json::Value& yposJson = legendJson["y"];

  if (legendType != "symbol")
  {
    xposJson = Json::Value(xpos + *lgs.layout.legend_xoffset);
    yposJson = Json::Value(ypos + *lgs.layout.legend_yoffset);
  }

  if (legendType == "isoband")
    update_isoband_legend(legendJson, legendId, legendHeader, unit, lgs, lgi, xpos, ypos);
  else if (legendType == "isoline")
    update_isoline_legend(legendJson, legendId, legendHeader, lgs, xpos, ypos);
  else if (legendType == "symbol")
    update_symbol_legend(legendJson, parameterName, lgs, lgi, xpos, ypos);

  return legendJson;
}

// Update the maximum label text lengths per language from the isoband labels
void update_text_lengths(LegendGraphicInfoItem& lgi, const Json::Value& isobands)
{
  Json::Value nulljson;
  for (const auto& isoband : isobands)
  {
    Json::Value label = isoband.get("label", nulljson);
    if (label.isNull())
      continue;

    // A plain string is a fixed text for all languages, as in Text::init
    if (label.isString())
    {
      Json::Value text = label;
      label = Json::Value(Json::objectValue);
      label["default"] = text;
    }
    if (!label.isObject())
      continue;

    Json::Value::Members members = label.getMemberNames();
    for (const auto& language : members)
    {
      Json::Value translationJson = label.get(language, nulljson);
      // The attributes of the label are not a translation
      if (translationJson.isObject() || translationJson.isArray())
        continue;
      std::string translation = (!translationJson.isNull() ? translationJson.asString() : "");
      Dali::text_dimension_t tdim = Dali::getTextDimension(translation, Dali::text_style_t());
      tdim.width *= 1.6;
      if (lgi.text_lengths.find(language) == lgi.text_lengths.end())
        lgi.text_lengths.insert(make_pair(language, 0));
      if (tdim.width > lgi.text_lengths.at(language))
        lgi.text_lengths[language] = tdim.width;
    }
  }
}

// Expand a symbol group into separate legend items
void expand_symbol_group(LegendGraphicInfo& ret,
                         const LegendGraphicInfoItem& lgi,
                         const Json::Value& symbolGroup)
{
  Json::Value nulljson;
  for (const auto& symbolJson : symbolGroup)
  {
    LegendGraphicInfoItem lgiSymbol;
    if (!lgi.asJsonValue("parameter_name").isNull())
      lgiSymbol.add("parameter_name", lgi.asJsonValue("parameter_name"));
    if (!lgi.asJsonValue("layer_type").isNull())
      lgiSymbol.add("layer_type", lgi.asJsonValue("layer_type"));
    auto json = symbolJson.get("symbol", nulljson);
    if (!json.isNull())
      lgiSymbol.add("symbol", json);
    json = symbolJson.get("attributes", nulljson);
    if (!json.isNull())
      lgiSymbol.add("attributes", json);
    json = symbolJson.get("lolimit", nulljson);
    if (!json.isNull())
      lgiSymbol.add("lolimit", json);
    json = symbolJson.get("hilimit", nulljson);
    if (!json.isNull())
      lgiSymbol.add("hilimit", json);

    ret.push_back(lgiSymbol);
  }
}

// Add the legend information of a layer with a layer type. Returns false if the sublayers
// should not be processed.
bool add_layer_legend_info(LegendGraphicInfo& ret,
                           const Json::Value& layerJson,
                           const Json::Value& layerTypeJson)
{
  Json::Value nulljson;
  LegendGraphicInfoItem lgi;

  std::string layerTypeString = layerTypeJson.asString();
  auto json = layerJson.get("parameter", nulljson);

  if (!json.isNull())
    lgi.add("parameter_name", json);

  if (layerTypeString == "icemap")
  {
    json = layerJson.get("layer_subtype", nulljson);

    if (!json.isNull())
      layerTypeString = json.asString();
    lgi.add("layer_subtype", json);
  }
  if (supportedStyleLayers.find(layerTypeString) == supportedStyleLayers.end())
    return false;

  lgi.add("layer_type", layerTypeJson);

  json = layerJson.get("isobands", nulljson);
  if (!json.isNull())
  {
    lgi.add("isobands", json);
    if (json.isArray())
      update_text_lengths(lgi, json);
  }
  json = layerJson.get("isolines", nulljson);
  if (!json.isNull())
    lgi.add("isolines", json);
  json = layerJson.get("css", nulljson);
  if (!json.isNull())
    lgi.add("css", json);
  // Single symbol
  json = layerJson.get("symbol", nulljson);
  if (!json.isNull())
  {
    lgi.add("symbol", json);
  }
  json = layerJson.get("symbols", nulljson);
  if (!json.isNull())
  {
    // Expand symbol group
    Json::Value symbolGroup = Layer::parseJsonString(json.toStyledString());
    if (symbolGroup.isArray())
    {
      expand_symbol_group(ret, lgi, symbolGroup);
      return false;
    }
  }
  json = layerJson.get("attributes", nulljson);
  if (!json.isNull())
  {
    json = json.get("class", nulljson);
    if (!json.isNull())
      lgi.add("class", json);
  }
  ret.push_back(lgi);
  return true;
}

LegendGraphicInfo get_legend_graphic_info(const Json::Value& layersJson)
{
  LegendGraphicInfo ret;
  Json::Value nulljson;

  for (const auto& layerJson : layersJson)
  {
    if (!layerJson.isNull())
    {
      auto layerTypeJson = layerJson.get("layer_type", nulljson);
      if (!layerTypeJson.isNull() && !add_layer_legend_info(ret, layerJson, layerTypeJson))
        continue;
    }

    auto layers_j = layerJson.get("layers", nulljson);
    if (!layers_j.isNull() && layers_j.isArray())
    {
      LegendGraphicInfo recursiveRet = get_legend_graphic_info(layers_j);
      ret.insert(ret.end(), recursiveRet.begin(), recursiveRet.end());
    }
  }

  return ret;
}

// Language support
void get_translations(const Json::Value& translationJson,
                      std::map<std::string, std::string>& translations)
{
  if (!translationJson.isNull())
  {
    Json::Value nulljson;
    Json::Value::Members languages = translationJson.getMemberNames();
    for (const auto& language : languages)
    {
      Json::Value translatedJson = translationJson.get(language, nulljson);
      std::string translation = (!translatedJson.isNull() ? translatedJson.asString() : "");
      translations.insert(std::make_pair(language, translation));
    }
  }
}

// Symbol settings of the legend graphics
void add_legend_symbols(const Json::Value& symbolsJson, LegendGraphicSettings& settings)
{
  Json::Value nulljson;
  Json::Value json;
  for (const auto& symbolJson : symbolsJson)
  {
    json = symbolJson.get("name", nulljson);
    if (!json.isNull())
    {
      std::string symbol_name = json.asString();
      LegendGraphicSymbol lgs(symbol_name);
      Json::Value translationJson = symbolJson.get("translation", nulljson);
      get_translations(translationJson, lgs.translations);
      for (const auto& item : lgs.translations)
        settings.languages.insert(item.first);
      if (settings.symbols.find(symbol_name) != settings.symbols.end())
      {
        settings.symbols[symbol_name] = lgs;
      }
      else
      {
        settings.symbols.insert(std::make_pair(symbol_name, lgs));
      }
    }
  }
}

// Settings for a parameter of the legend graphics
void add_legend_parameter(const Json::Value& parameterJson, LegendGraphicSettings& settings)
{
  Json::Value nulljson;
  Json::Value json;
  std::string data_name;
  std::string name;
  std::string unit;
  bool hide_title = false;

  json = parameterJson.get("data_name", nulljson);
  if (!json.isNull())
    data_name = json.asString();
  json = parameterJson.get("name", nulljson);
  if (!json.isNull())
    name = json.asString();
  json = parameterJson.get("unit", nulljson);
  if (!json.isNull())
    unit = json.asString();
  json = parameterJson.get("hide_title", nulljson);
  if (!json.isNull())
    hide_title = json.asBool();

  if (!data_name.empty())
  {
    std::vector<std::string> param_names;
    boost::algorithm::split(param_names, data_name, boost::algorithm::is_any_of(","));
    // Language support
    Json::Value translationJson = parameterJson.get("translation", nulljson);
    std::map<std::string, std::string> translations;
    get_translations(translationJson, translations);
    for (const auto& item : translations)
      settings.languages.insert(item.first);
    for (const auto& param_name : param_names)
    {
      settings.parameters.insert(
          std::make_pair(param_name, LegendGraphicParameter(param_name, name, unit, hide_title)));
      if (!translations.empty())
        settings.parameters[param_name].translations = translations;
      for (const auto& item : translations)
      {
        Dali::text_dimension_t tdim = Dali::getTextDimension(item.second, Dali::text_style_t());
        settings.parameters[param_name].text_lengths[item.first] = (tdim.width * 1.6);
      }
    }
  }
}

// Parameter settings of the legend graphics
void add_legend_parameters(const Json::Value& parametersJson, LegendGraphicSettings& settings)
{
  for (const auto& parameterJson : parametersJson)
    add_legend_parameter(parameterJson, settings);
}

// Layout settings of the legend graphics
void set_legend_layout(const Json::Value& layoutJson, LegendGraphicSettings& settings)
{
  Json::Value nulljson;
  Json::Value json;
  json = layoutJson.get("param_name_xoffset", nulljson);
  if (!json.isNull())
    settings.layout.param_name_xoffset = json.asInt();
  json = layoutJson.get("param_name_yoffset", nulljson);
  if (!json.isNull())
    settings.layout.param_name_yoffset = json.asInt();
  json = layoutJson.get("param_unit_xoffset", nulljson);
  if (!json.isNull())
    settings.layout.param_unit_xoffset = json.asInt();
  json = layoutJson.get("param_unit_yoffset", nulljson);
  if (!json.isNull())
    settings.layout.param_unit_yoffset = json.asInt();
  json = layoutJson.get("symbol_group_x_padding", nulljson);
  if (!json.isNull())
    settings.layout.symbol_group_x_padding = json.asInt();
  json = layoutJson.get("symbol_group_y_padding", nulljson);
  if (!json.isNull())
    settings.layout.symbol_group_y_padding = json.asInt();
  json = layoutJson.get("symbol_text_xoffset", nulljson);
  if (!json.isNull())
    settings.layout.symbol_text_xoffset = json.asInt();
  json = layoutJson.get("symbol_text_yoffset", nulljson);
  if (!json.isNull())
    settings.layout.symbol_text_yoffset = json.asInt();
  json = layoutJson.get("legend_xoffset", nulljson);
  if (!json.isNull())
    settings.layout.legend_xoffset = json.asInt();
  json = layoutJson.get("legend_yoffset", nulljson);
  if (!json.isNull())
    settings.layout.legend_yoffset = json.asInt();
  json = layoutJson.get("legend_width", nulljson);
  if (!json.isNull())
    settings.layout.legend_width = json.asInt();

  json = layoutJson.get("legend_width_per_language", nulljson);
  if (!json.isNull())
  {
    Json::Value::Members languages = json.getMemberNames();
    for (const auto& language : languages)
    {
      Json::Value widthJson = json.get(language, nulljson);
      unsigned int l_width =
          (!widthJson.isNull() ? widthJson.asInt() : *(settings.layout.legend_width));
      settings.layout.legend_width_per_language.insert(std::make_pair(language, l_width));
    }
  }
}

void get_legend_graphic_settings(const Json::Value& root, LegendGraphicSettings& settings)
{
  Json::Value nulljson;

  auto json = root.get("defs", nulljson);

  if (json.isNull())
    return;

  auto legendGraphicJson = json.get("get_legend_graphic", nulljson);

  if (legendGraphicJson.isNull())
    return;

  auto symbolsJson = legendGraphicJson.get("symbols", nulljson);
  // symbols
  add_legend_symbols(symbolsJson, settings);

  auto parametersJson = legendGraphicJson.get("parameters", nulljson);
  // parameters
  add_legend_parameters(parametersJson, settings);

  // layout
  auto layoutJson = legendGraphicJson.get("layout", nulljson);

  if (layoutJson.isNull())
    return;

  set_legend_layout(layoutJson, settings);
}

unsigned int isoband_legend_width(const Json::Value& json, unsigned int def)
{
  Json::Value nulljson;
  auto widthJson = json.get("fixed_width", nulljson);
  unsigned int ret = def;

  try
  {
    if (!widthJson.isNull())
    {
      if (widthJson.isConvertibleTo(Json::ValueType::uintValue))
        ret = widthJson.asUInt();
      if (widthJson.isConvertibleTo(Json::ValueType::stringValue))
        ret = Fmi::stoi(widthJson.asString());
    }
  }
  catch (...)
  {
    throw Fmi::Exception(BCP,
                         "'fixed_width' attribute must be integer: " + widthJson.toStyledString());
  }

  return ret;
}  // namespace

unsigned int isoband_legend_height(const Json::Value& json)
{
  unsigned int ret = 0;
  Json::Value nulljson;

  if (json.isNull())
    return 0;

  auto jsonItem = json.get("isobands", nulljson);
  Spine::JSON::dereference(jsonItem);
  if (!jsonItem.isNull() && jsonItem.isArray())
  {
    auto numberOfIsobands = jsonItem.size();
    unsigned int dy = 0;
    unsigned int yOffset = 0;
    jsonItem = json.get("dy", nulljson);
    if (!jsonItem.isNull())
      dy = jsonItem.asInt();
    jsonItem = json.get("y", nulljson);
    if (!jsonItem.isNull())
      yOffset = jsonItem.asInt();
    ret = (yOffset + (numberOfIsobands * dy) + 20);
  }
  else
  {
    auto layersJson = json.get("layers", nulljson);

    if (!layersJson.isNull() && layersJson.isArray())
    {
      unsigned int size = 0;
      for (const auto& layer : layersJson)
      {
        unsigned int sizeOfIsobands = isoband_legend_height(layer);
        size = std::max(sizeOfIsobands, size);
      }
      ret = size;
    }
  }

  return ret;
}

std::string get_online_resource_string(const std::string& styleName, const std::string& layerName)
{
  std::string ret =
      "__hostname____apikey__/"
      "wms?service=WMS&amp;request=GetLegendGraphic&amp;version=1.3.0&amp;sld_version=1.1.0&amp;"
      "style=";
  ret += Spine::HTTP::urlencode(styleName);
  ret += +"&amp;format=image%2Fpng&amp;layer=";
  ret += Spine::HTTP::urlencode(layerName);

  return ret;
}

std::string get_online_resource_string(const std::string& styleName,
                                       const std::string& layerName,
                                       const std::string& originalLayerName)
{
  auto ret = get_online_resource_string(styleName, layerName);
  ret += "&amp;sourcelayer=";
  ret += Spine::HTTP::urlencode(originalLayerName);

  return ret;
}

std::map<std::string, Json::Value> get_substitutions(const Json::Value& root,
                                                     const std::string& layerName)
{
  std::map<std::string, Json::Value> ret;

  if (layerName.empty())  // safety check
    return ret;

  Json::Value nulljson;
  Json::Value legend = root.get("legend", nulljson);

  if (legend.isNull() || !legend.isObject())
    return ret;

  // Matching variant legend substitutions found, store them

  const auto members = legend.getMemberNames();
  for (const auto& member : members)
    ret.insert({member, legend[member]});

  return ret;
}

// Add a style from the styles configuration. Returns true if the style is the default style.
// Note that the style settings are inherited from the previous styles.
bool add_configured_style(const Json::Value& style_json,
                          LayerStyle& layerStyle,
                          std::map<std::string, LayerStyle>& ret,
                          std::map<std::string, std::string>& legendFiles,
                          const std::string& layerName,
                          const LayerConfig& config)
{
  Json::Value nulljson;
  auto json_value = style_json.get("name", nulljson);
  if (json_value.isNull())
    throw Fmi::Exception(BCP, "Layer styles must have a name");

  layerStyle.name = json_value.asString();

  json_value = style_json.get("title", nulljson);
  if (!json_value.isNull())
  {
    layerStyle.title = Dali::Text("Style Title");
    layerStyle.title->init(json_value, config.getDaliConfig());
  }
  json_value = style_json.get("abstract", nulljson);
  if (!json_value.isNull())
  {
    layerStyle.abstract = Dali::Text("Style Abstract");
    layerStyle.abstract->init(json_value, config.getDaliConfig());
  }

  auto legend_url_json = style_json.get("legend_url", nulljson);
  if (!legend_url_json.isNull())
  {
    json_value = legend_url_json.get("format", nulljson);
    if (!json_value.isNull())
      layerStyle.legend_url.format = json_value.asString();
    json_value = legend_url_json.get("online_resource", nulljson);
    if (!json_value.isNull())
      layerStyle.legend_url.online_resource = json_value.asString();

    ret.insert(std::make_pair(layerStyle.name, layerStyle));
  }
  else
  {
    auto legend_url_layer_json = style_json.get("legend_url_layer", nulljson);
    if (!legend_url_layer_json.isNull())
    {
      auto legendLayerName = legend_url_layer_json.asString();
      auto legendLayerStyleName = std::string("default");
      auto legend_url_layer_style_json = style_json.get("legend_url_layer_style", nulljson);
      if (!legend_url_layer_style_json.isNull())
        legendLayerStyleName = legend_url_layer_style_json.asString();
      layerStyle.legend_url.online_resource =
          get_online_resource_string(legendLayerStyleName, legendLayerName, layerName);
      legendFiles.insert(make_pair(layerStyle.name, legendLayerName));
      ret.insert(std::make_pair(layerStyle.name, layerStyle));
    }
    else
    {
      layerStyle.legend_url.online_resource =
          get_online_resource_string(layerStyle.name, layerName);
      ret.insert(std::make_pair(layerStyle.name, layerStyle));
    }
    CaseInsensitiveComparator cicomp;
    if (cicomp(layerStyle.name, "default"))
      return true;
  }
  return false;
}

std::map<std::string, LayerStyle> get_styles(const Json::Value& root,
                                             const std::string& layerName,
                                             std::map<std::string, std::string>& legendFiles,
                                             const LayerConfig& config)
{
  std::map<std::string, LayerStyle> ret;
  Json::Value nulljson;

  // 1) Read "legend_url_layer"-parameter and use it to generate styles entry
  Json::Value json = root.get("legend_url_layer", nulljson);
  if (!json.isNull())
  {
    LayerStyle layerStyle;
    std::string name = json.asString();
    // Alternative style defined for legend_url_layer
    json = root.get("legend_url_layer_style", nulljson);
    if (!json.isNull())
      layerStyle.name = json.asString();
    layerStyle.legend_url.online_resource =
        get_online_resource_string(layerStyle.name, name, layerName);

    layerStyle.title = Dali::Text("Style Title", "Default style");
    legendFiles.insert(make_pair(layerStyle.name, name));
    ret.insert(std::make_pair(layerStyle.name, layerStyle));
  }

  // 2) Read styles vector from configuration and generate layer styles
  json = root.get("styles", nulljson);
  if (!json.isNull())
  {
    if (!json.isArray())
      throw Fmi::Exception(BCP, "Layer styles settings must be an array");

    bool addDefaultStyle = true;

    for (const auto& style_json : json)
    {
      LayerStyle layerStyle;
      if (add_configured_style(style_json, layerStyle, ret, legendFiles, layerName, config))
        addDefaultStyle = false;
    }
    if (addDefaultStyle)
    {
      LayerStyle layerStyle;
      layerStyle.legend_url.online_resource =
          get_online_resource_string(layerStyle.name, layerName);

      json = root.get("title", nulljson);
      if (!json.isNull())
      {
        layerStyle.title = Dali::Text("Style Title");
        layerStyle.title->init(json, config.getDaliConfig());
      }
      else
        layerStyle.title = Dali::Text("Style Title", "Default style");

      ret.insert(std::make_pair(layerStyle.name, layerStyle));
    }
  }

  // 3) Generate layer styles automatically from configuration
  if (ret.empty())
  {
    LayerStyle layerStyle;
    layerStyle.legend_url.online_resource = get_online_resource_string(layerStyle.name, layerName);

    json = root.get("title", nulljson);
    if (!json.isNull())
    {
      layerStyle.title = Dali::Text("Style Title");
      layerStyle.title->init(json, config.getDaliConfig());
    }
    else
      layerStyle.title = Dali::Text("Style Title", "Default style");

    json = root.get("abstract", nulljson);
    if (!json.isNull())
    {
      layerStyle.abstract = Dali::Text("Style Abstract");
      layerStyle.abstract->init(json, config.getDaliConfig());
    }
    ret.insert(std::make_pair(layerStyle.name, layerStyle));
  }
  return ret;
}

std::map<std::string, Json::Value> readLegendDirectory(const std::string& legendDirectory,
                                                       const Spine::JsonCache& cache)
{
  std::map<std::string, Json::Value> ret;

  std::filesystem::path p(legendDirectory);
  if (std::filesystem::exists(p) && std::filesystem::is_directory(p))
  {
    std::filesystem::directory_iterator end_itr;
    for (std::filesystem::directory_iterator itr(legendDirectory); itr != end_itr; ++itr)
    {
      if (is_regular_file(itr->status()))
      {
        std::string name = Fmi::ascii_tolower_copy(itr->path().stem().string());
        Json::Value json = cache.get(itr->path());
        ret.insert(std::make_pair(name, json));
      }
    }
  }

  return ret;
}

std::map<std::string, Json::Value> readLegendFiles(const std::string& wmsroot,
                                                   const Spine::JsonCache& cache,
                                                   const std::string& customer)
{
  // First read common templates from wmsroot/legends/templates
  std::map<std::string, Json::Value> legend_templates =
      readLegendDirectory(wmsroot + "/legends/templates", cache);
  // Then read customer specific templates from wmsroot/customer/legends/templates
  std::map<std::string, Json::Value> customer_specific =
      readLegendDirectory(wmsroot + "/customers/" + customer + "/legends/templates", cache);
  // Merge and replace common templates with customer specific templates
  for (const auto& t : customer_specific)
  {
    std::string name = Fmi::ascii_tolower_copy(t.first);
    if (legend_templates.find(name) == legend_templates.end())
      legend_templates.insert(std::make_pair(name, t.second));
    else
      legend_templates[name] = t.second;
  }

  return legend_templates;
}

NamedLegendGraphicInfo get_named_info(const Json::Value& root,
                                      const std::string& name,
                                      const std::map<std::string, LayerStyle>& styles,
                                      const std::map<std::string, std::string>& legendfiles)
{
  NamedLegendGraphicInfo named_lgi;

  for (const auto& item : styles)
  {
    const std::string& styleName = item.first;

    // If external legend file used, no need to continue
    // width, height is set later
    if (legendfiles.find(styleName) != legendfiles.end())
      continue;

    std::string legendGraphicInfoName = name + "::" + styleName;

    if (named_lgi.find(legendGraphicInfoName) == named_lgi.end())
      named_lgi.insert(make_pair(legendGraphicInfoName, LegendGraphicInfo()));

    // Read layer file and gather info needed for legends
    LegendGraphicInfo& legendGraphicInfo = named_lgi[legendGraphicInfoName];

    // Set right style add getCapabilities Style info
    Json::Value modifiedLayer = root;
    useStyle(modifiedLayer, styleName);

    Json::Value nulljson;
    auto viewsJson = modifiedLayer.get("views", nulljson);
    if (!viewsJson.isNull() && viewsJson.isArray())
    {
      for (const auto& viewJson : viewsJson)
      {
        auto layersJson = viewJson.get("layers", nulljson);
        if (!layersJson.isNull() && layersJson.isArray())
        {
          LegendGraphicInfo lgi = get_legend_graphic_info(layersJson);
          if (!lgi.empty())
            legendGraphicInfo.insert(legendGraphicInfo.end(), lgi.begin(), lgi.end());
        }
      }
    }
  }
  return named_lgi;
}

}  // namespace

// Remember to run updateLayerMetaData before using the layer!
Layer::Layer(LayerConfig lc) : queryable(true), config(std::move(lc))
{
  config.getDaliConfig().getConfig().lookupValue("wms.get_capabilities.update_interval",
                                                 metadataUpdateInterval);

  geographicBoundingBox.xMin = 0.0;
  geographicBoundingBox.xMax = 0.0;
  geographicBoundingBox.yMin = 0.0;
  geographicBoundingBox.yMax = 0.0;
}

namespace
{
// The legend template files and their settings
struct LegendTemplates
{
  const std::map<std::string, Json::Value>& files;
  const std::map<std::string, LegendGraphicSettings>& settings;
  const LegendGraphicSettings& layerSettings;
};

// Legends are identified by parameter name + layer type (e.g. Temperature_isoline,
// Temperature_isoband), or by plain layer type (e.g. isoline, isoband). Returns an empty
// key if there is no template.
std::string legend_template_key(const std::string& parameterName,
                                const std::string& layerType,
                                const std::map<std::string, Json::Value>& templateFiles,
                                bool& isGenericTemplate)
{
  std::string key = Fmi::ascii_tolower_copy(parameterName + "_" + layerType);
  if (parameterName.empty() || templateFiles.find(key) == templateFiles.end())
  {
    key = Fmi::ascii_tolower_copy(layerType);
    if (templateFiles.find(key) != templateFiles.end())
    {
      isGenericTemplate = true;
    }
    else
    {
      key.clear();
    }
  }
  return key;
}

// Add the legend of an isoband or isoline layer
void add_layer_legend(LegendGraphicResult& result,
                      const LegendGraphicInfoItem& lgi,
                      const std::string& layerType,
                      const std::string& parameterName,
                      const std::string& key,
                      bool isGenericTemplate,
                      const std::string& language,
                      const LegendTemplates& templates,
                      LegendGraphicSettings& actualSettings,
                      unsigned int& xpos,
                      unsigned int ypos,
                      unsigned int& uniqueId,
                      const LayerConfig& config,
                      const std::string& customer)
{
  const auto& templateFiles = templates.files;
  const auto& templateSettings = templates.settings;
  const auto& layerSettings = templates.layerSettings;

  // 3) Settings from template file will overwrite the previous settings (default settings,
  // wms.conf)
  const auto& templateJson = templateFiles.at(key);
  actualSettings.merge(templateSettings.at(key));

  // 4) Settings from layer file (product file) will overwrite the previous settings (default
  // settings, wms.conf, template file)
  actualSettings.merge(layerSettings);

  LegendGraphicParameter lgp(parameterName);
  const LegendGraphicParameter& parameterSettings =
      (actualSettings.parameters.find(parameterName) != actualSettings.parameters.end()
           ? actualSettings.parameters.at(parameterName)
           : lgp);

  std::string legendHeader = get_legend_title_string(parameterSettings, language);

  // Generic template file is the same for all layers of same type (e.g. all isobands),
  // non-generic is parameter-specific and only location need to be modified here
  auto legendJson = process_legend_json(templateJson,
                                        layerType,
                                        parameterName,
                                        isGenericTemplate,
                                        legendHeader,
                                        parameterSettings.unit,
                                        actualSettings,
                                        lgi,
                                        xpos,
                                        ypos,
                                        uniqueId++);

  unsigned int labelHeight = 0;
  unsigned int isobandWidth = 0;
  if (layerType == "isoband")
  {
    std::string customerRoot =
        (config.getDaliConfig().rootDirectory(true) + "/customers/" + customer);
    std::string layersRoot = customerRoot + "/layers/";

    Spine::JSON::preprocess(
        legendJson, config.getDaliConfig().rootDirectory(true), layersRoot, config.getJsonCache());

    labelHeight = isoband_legend_height(legendJson);
    isobandWidth = isoband_legend_width(legendJson, *(actualSettings.layout.legend_width));
    unsigned int localizedWidth =
        lgi.labelWidth(language, config.getDaliConfig().defaultLanguage());
    if (actualSettings.layout.legend_xoffset)
      localizedWidth += *(actualSettings.layout.legend_xoffset);

    isobandWidth = std::max(isobandWidth, localizedWidth);
  }
  else if (layerType == "isoline")
  {
    labelHeight = ypos + (*actualSettings.layout.legend_yoffset * 2);
  }

  result.height = std::max(result.height, labelHeight);

  result.legendLayers.push_back(legendJson.toStyledString());

  xpos +=
      (*(actualSettings.layout.legend_width) > isobandWidth ? *(actualSettings.layout.legend_width)
                                                            : isobandWidth);
}

// Add the legends of the symbol groups
void add_symbol_group_legends(LegendGraphicResult& result,
                              const NamedLegendGraphicInfo& lgiSymbols,
                              const std::string& language,
                              const LegendTemplates& templates,
                              const LegendGraphicSettings& actualSettings,
                              unsigned int xpos,
                              unsigned int ypos,
                              unsigned int uniqueId)
{
  Json::Value nulljson;
  const auto& templateFiles = templates.files;
  const auto& templateSettings = templates.settings;
  const auto& layerSettings = templates.layerSettings;

  for (const auto& symbol : lgiSymbols)
  {
    std::string templateName = Fmi::ascii_tolower_copy(symbol.first + "_symbol");
    if (symbol.first.empty() || templateFiles.find(templateName) == templateFiles.end())
      templateName = "symbol";

    LegendGraphicSettings actualSymbolSettings = actualSettings;
    // 3) Settings from template file will overwrite the previous settings (default settings,
    // wms.conf)
    actualSymbolSettings.merge(templateSettings.at(templateName));
    // 4) Settings from layer file (product file) will overwrite the previous settings
    // (default settings, wms.conf, template file)
    actualSymbolSettings.merge(layerSettings);

    Json::Value symbolTemplate = templateFiles.at(templateName);
    const LegendGraphicInfo& legendGraphicInfo = symbol.second;

    symbolTemplate = process_symbol_group_json(
        symbolTemplate, actualSymbolSettings, legendGraphicInfo, language, xpos, ypos, uniqueId);

    result.legendLayers.push_back(symbolTemplate.toStyledString());
    auto layersJson = symbolTemplate.get("layers", nulljson);
    if (!layersJson.isNull() && layersJson.isArray())
    {
      for (const auto& layer : layersJson)
      {
        get_legend_dimension(layer, "attributes", result.width, result.height);
        get_legend_dimension(layer, "positions", result.width, result.height);
      }
    }
    result.width += *actualSymbolSettings.layout.symbol_group_x_padding;
    result.height += *actualSettings.layout.symbol_group_y_padding;
  }
}

// Make sure the legend is wide enough for the parameter names
void include_parameter_name_widths(LegendGraphicResult& result,
                                   const std::set<std::string>& parameterNames,
                                   const LegendGraphicSettings& actualSettings,
                                   const std::string& language)
{
  for (const auto& name : parameterNames)
  {
    Dali::text_dimension_t tdim = Dali::getTextDimension(name, Dali::text_style_t());
    unsigned int data_name_width = (tdim.width * 1.6);
    unsigned int parameter_name_width = data_name_width;

    if (actualSettings.parameters.find(name) != actualSettings.parameters.end())
    {
      const auto& lgp = actualSettings.parameters.at(name);
      tdim = Dali::getTextDimension(lgp.given_name, Dali::text_style_t());
      unsigned int given_name_width = (tdim.width * 1.6);
      parameter_name_width = std::max(data_name_width, given_name_width);
      // Translation of parameter overrides original parameter name
      if (lgp.text_lengths.find(language) != lgp.text_lengths.end())
        parameter_name_width = lgp.text_lengths.at(language);
    }
    if (actualSettings.layout.legend_xoffset)
      parameter_name_width += *actualSettings.layout.legend_xoffset;
    result.width = std::max(parameter_name_width, result.width);
  }
}

// Add the legends of the named legend graphic info
void add_named_legend(LegendGraphicResult& result,
                      const LegendGraphicInfo& legendGraphicInfo,
                      const std::string& language,
                      const LegendTemplates& templates,
                      LegendGraphicSettings& actualSettings,
                      unsigned int& uniqueId,
                      const LayerConfig& config,
                      const std::string& customer)
{
  std::set<std::string> parameterNames;
  unsigned int xpos = 0;
  unsigned int ypos = 0;

  // Vector of symbol groups for PrecipitationForm, CloudBase2, ...
  NamedLegendGraphicInfo lgiSymbols;
  for (const auto& lgi : legendGraphicInfo)
  {
    std::string layerType = lgi.asString("layer_type");
    std::string layerSubType = lgi.asString("layer_subtype");
    std::string parameterName = lgi.asString("parameter_name");

    parameterNames.insert(parameterName);

    if (layerType == "icemap" && layerSubType == "symbol")
      layerType = "symbol";

    // Handle all symbols together in the end
    if (layerType == "symbol")
    {
      lgiSymbols[parameterName].push_back(lgi);
      continue;
    }

    bool isGenericTemplate = false;
    std::string key =
        legend_template_key(parameterName, layerType, templates.files, isGenericTemplate);
    if (key.empty())
      continue;

    add_layer_legend(result,
                     lgi,
                     layerType,
                     parameterName,
                     key,
                     isGenericTemplate,
                     language,
                     templates,
                     actualSettings,
                     xpos,
                     ypos,
                     uniqueId,
                     config,
                     customer);
  }

  result.width = xpos;

  // Finally all symbol groups are handled
  if (!lgiSymbols.empty())
    add_symbol_group_legends(
        result, lgiSymbols, language, templates, actualSettings, xpos, ypos, uniqueId);

  include_parameter_name_widths(result, parameterNames, actualSettings, language);
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Set width, height in GetLegendGraphic URL
 */
// ----------------------------------------------------------------------

void Layer::setLegendUrlSizes()
{
  for (const auto& item : itsLegendGraphicResults)
  {
    const LegendGraphicResultPerLanguage& languageResult = itsLegendGraphicResults[item.first];
    for (const auto& item2 : item.second)
    {
      if (item2.first == config.getDaliConfig().defaultLanguage())
      {
        const LegendGraphicResult& result =
            languageResult.at(config.getDaliConfig().defaultLanguage());

        std::string styleName = item.first.substr(item.first.rfind("::") + 2);
        if (itsStyles.find(styleName) != itsStyles.end())
        {
          // Width, height must be > 0
          if ((result.width == 0 || result.height == 0) && !hidden)
          {
            itsStyles.erase(styleName);
            continue;
          }
          itsStyles[styleName].legend_url.online_resource +=
              ("&amp;width=" + Fmi::to_string(result.width) +
               "&amp;height=" + Fmi::to_string(result.height));
          itsStyles[styleName].legend_url.width = Fmi::to_string(result.width);
          itsStyles[styleName].legend_url.height = Fmi::to_string(result.height);
        }
      }
    }
  }
}

void Layer::initLegendGraphicInfo(const Json::Value& root)
{
  Json::Value nulljson;

  // Read width, height from product file
  auto json = root.get("width", nulljson);
  if (!json.isNull())
    width = json.asInt();
  json = root.get("height", nulljson);
  if (!json.isNull())
    height = json.asInt();

  // 1) Default settings
  LegendGraphicSettings actualSettings(true);  // Default values

  // 2) Settings from wms.conf
  LegendGraphicSettings configSettings = config.getLegendGraphicSettings();
  actualSettings.merge(configSettings);

  // 3) Settings from layer file (product file)
  LegendGraphicSettings layerSettings;
  get_legend_graphic_settings(root, layerSettings);

  // Enable languages listed in layers in addition to configured ones
  std::set<std::string> languages = config.getDaliConfig().languages();
  languages.insert(layerSettings.languages.begin(), layerSettings.languages.end());

  // 4) Read generic and parameter specific template files and merge them
  std::map<std::string, Json::Value> templateFiles =
      readLegendFiles(config.getDaliConfig().rootDirectory(true), config.getJsonCache(), customer);
  std::map<std::string, LegendGraphicSettings> templateSettings;

  for (const auto& item : templateFiles)
  {
    LegendGraphicSettings settings;
    get_legend_graphic_settings(item.second, settings);
    templateSettings.insert(std::make_pair(item.first, settings));
    if (!settings.languages.empty())
      languages.insert(settings.languages.begin(), settings.languages.end());
  }

  // Get layer styles
  itsStyles = get_styles(root, name, itsLegendFiles, config);
  itsSubstitutions = get_substitutions(root, name);

  NamedLegendGraphicInfo named_lgi = get_named_info(root, name, itsStyles, itsLegendFiles);

  const LegendTemplates templates{templateFiles, templateSettings, layerSettings};

  unsigned int uniqueId = 0;
  for (const auto& language : languages)
  {
    for (const auto& item : named_lgi)
    {
      LegendGraphicResultPerLanguage& languageResult = itsLegendGraphicResults[item.first];
      LegendGraphicResult& result = languageResult[language];

      add_named_legend(
          result, item.second, language, templates, actualSettings, uniqueId, config, customer);
    }
  }

  // Set width, height in GetLegendGraphic URL
  setLegendUrlSizes();
}

LegendGraphicResult Layer::getLegendGraphic(const std::string& legendGraphicID,
                                            const std::string& language) const
{
  if (itsLegendGraphicResults.find(legendGraphicID) != itsLegendGraphicResults.end())
  {
    const auto& layerLGR = itsLegendGraphicResults.at(legendGraphicID);

    if (layerLGR.find(language) != layerLGR.end())
      return layerLGR.at(language);

    return layerLGR.at(config.getDaliConfig().defaultLanguage());
  }

  return {};
}

bool Layer::isValidInterval(int interval_start, int interval_end) const
{
  if (!intervalDimension)
    return false;

  return intervalDimension->isValidInterval(interval_start, interval_end);
}

bool Layer::isValidCRS(const std::string& theCRS) const
{
  try
  {
    auto crs = theCRS;
    if (boost::algorithm::starts_with(crs, "AUTO2:"))
    {
      auto pos = crs.find(',');
      crs = crs.substr(0, pos);
    }

    // Disabled explicitly?
    if (disabled_refs.find(crs) != disabled_refs.end())
      return false;

    // Disabled if not in the known list at all
    auto ref = refs.find(crs);
    if (ref == refs.end())
      return false;

    // Known, and enabled explicitly?
    if (enabled_refs.find(crs) != enabled_refs.end())
      return true;

    // Enabled by default?
    return ref->second.enabled;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating CRS failed!");
  }
}

bool Layer::isValidStyle(const std::string& theStyle) const
{
  try
  {
    return (itsStyles.find(theStyle) != itsStyles.end());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating style failed!");
  }
}

std::optional<int> Layer::getDefaultMember() const
{
  if (memberDimension)
    return memberDimension->getDefaultMember();
  return {};
}

bool Layer::isValidMember(int theMember) const
{
  return memberDimension && memberDimension->isValidMember(theMember);
}

bool Layer::isValidElevation(int theElevation) const
{
  try
  {
    if (elevationDimension)
      return elevationDimension->isValidElevation(theElevation);

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating time failed!");
  }
}

bool Layer::isValidReferenceTime(const Fmi::DateTime& theReferenceTime) const
{
  try
  {
    if (timeDimensions)
      return timeDimensions->isValidReferenceTime(theReferenceTime);

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating reference time failed!");
  }
}

bool Layer::isValidTime(const Fmi::DateTime& theTime,
                        const std::optional<Fmi::DateTime>& theReferenceTime) const
{
  try
  {
    if (timeDimensions)
      return timeDimensions->isValidTime(theTime, theReferenceTime);

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating time failed!");
  }
}

bool Layer::currentValue() const
{
  try
  {
    // if time dimension is not present, time-option is irrelevant
    return (timeDimensions ? timeDimensions->currentValue() : true);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating current time failed!");
  }
}

Fmi::DateTime Layer::mostCurrentTime(const std::optional<Fmi::DateTime>& reference_time) const
{
  try
  {
    return (timeDimensions ? timeDimensions->mostCurrentTime(reference_time)
                           : Fmi::DateTime::NOT_A_DATE_TIME);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Validating most current time!");
  }
}

std::string Layer::info() const
{
  try
  {
    std::stringstream ss;

    ss << *this;

    return ss.str();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "WMS info operation failed!");
  }
}

namespace
{
std::ostream& operator<<(std::ostream& ost, const std::optional<int>& var)
{
  if (!var)
    ost << "-";
  else
    ost << *var;
  return ost;
}
}  // namespace

std::ostream& operator<<(std::ostream& ost, const Layer& layer)
{
  try
  {
    const std::string missing = "-";
    const char* sep = "*******************************\n";
    ost << sep << "name: " << layer.name << " **********"
        << "\n"
        << "customer: " << (layer.customer.empty() ? "-" : layer.customer) << "\n"
        << "title: " << (layer.title ? layer.title->dump() : "-") << "\n"
        << "abstract: " << (layer.abstract ? layer.abstract->dump() : "-") << "\n"
        << "keywords: "
        << (!layer.keywords ? missing : boost::algorithm::join(*layer.keywords, " ")) << "\n"
        << "opaque: " << layer.opaque << "\n"
        << "queryable: " << layer.queryable << "\n"
        << "cascaded: " << layer.cascaded << "\n"
        << "no_subsets: " << layer.no_subsets << "\n"
        << "fixed_width: " << layer.fixed_width << "\n"
        << "fixed_height:" << layer.fixed_height << "\n"
        << "geographicBoundingBox:\n"
        << "   westBoundLongitude=" << layer.geographicBoundingBox.xMin << " "
        << "southBoundLatitude=" << layer.geographicBoundingBox.yMin << " "
        << "eastBoundLongitude=" << layer.geographicBoundingBox.xMax << " "
        << "northBoundLatitude=" << layer.geographicBoundingBox.yMax << "\n";

    ost << "crs:\n";
    for (const auto& c : layer.refs)
    {
      if (c.first == c.second.proj)
        ost << "   " << c.first << '\n';
      else
        ost << "   " << c.first << "='" << c.second.proj << "'\n";
    }

    ost << "styles:";
    for (const auto& style : layer.itsStyles)
      ost << style.first << " ";

    if (layer.timeDimensions)
      ost << "\ntimeDimensions: " << *layer.timeDimensions;
    else
      ost << "\ntimeDimensions: -";

    ost << sep;

    return ost;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Printing the parsed WMS layer settings failed!");
  }
}

namespace
{
// The bounding box of a longitude-latitude box in a projected coordinate system. The edges of
// the box are curves in the projection, and its bottom left and top right corner do not span
// the bounding box: for example in ETRS-TM35FIN the south-eastern corner of the area of Finland
// is 90 kilometres further east than the north-eastern one.

std::optional<Fmi::BBox> project_box(const Fmi::CoordinateTransformation& transformation,
                                     double west,
                                     double south,
                                     double east,
                                     double north)
{
  // No box is produced unless the corners can be projected

  double x1 = west;
  double y1 = south;
  double x2 = east;
  double y2 = north;
  if (!transformation.transform(x1, y1) || !transformation.transform(x2, y2))
    return {};

  // The points of the edges, around the box from the bottom left corner

  const int steps = 1000;
  std::vector<double> x;
  std::vector<double> y;
  x.reserve(4 * steps);
  y.reserve(4 * steps);
  for (int i = 0; i < steps; i++)
  {
    const double lon = west + i * (east - west) / steps;
    const double lat = south + i * (north - south) / steps;
    x.push_back(lon);
    y.push_back(south);
    x.push_back(east);
    y.push_back(lat);
    x.push_back(west + east - lon);
    y.push_back(north);
    x.push_back(west);
    y.push_back(south + north - lat);
  }

  // The points which cannot be projected are not numbers
  transformation.transform(x, y);

  Fmi::BBox box(std::min(x1, x2), std::max(x1, x2), std::min(y1, y2), std::max(y1, y2));
  for (std::size_t i = 0; i < x.size(); i++)
    if (std::isfinite(x[i]) && std::isfinite(y[i]))
    {
      box.west = std::min(box.west, x[i]);
      box.east = std::max(box.east, x[i]);
      box.south = std::min(box.south, y[i]);
      box.north = std::max(box.north, y[i]);
    }
  return box;
}

// The layers of the same data have the same boxes

std::mutex projected_box_mutex;
std::map<std::string, std::optional<Fmi::BBox>> projected_boxes;
const std::size_t max_projected_boxes = 10000;

std::optional<Fmi::BBox> cached_project_box(const std::string& proj,
                                            double west,
                                            double south,
                                            double east,
                                            double north)
{
  const auto key = fmt::format("{}|{}|{}|{}|{}", proj, west, south, east, north);
  {
    std::lock_guard<std::mutex> lock(projected_box_mutex);
    const auto pos = projected_boxes.find(key);
    if (pos != projected_boxes.end())
      return pos->second;
  }

  const Fmi::SpatialReference wgs84("WGS84");
  const Fmi::SpatialReference target(proj);
  const Fmi::CoordinateTransformation transformation(wgs84, target);

  // Kept easting first, the output decides the axis order
  auto box = project_box(transformation, west, south, east, north);

  std::lock_guard<std::mutex> lock(projected_box_mutex);
  if (projected_boxes.size() >= max_projected_boxes)
    projected_boxes.clear();
  projected_boxes.emplace(key, box);
  return box;
}
}  // namespace

void Layer::initProjectedBBoxes()
{
  for (const auto& id_ref : refs)
  {
    const auto& id = id_ref.first;
    const auto& ref = id_ref.second;

    if (!isValidCRS(id))
      continue;

    if (ref.geographic)
      continue;

    if (boost::algorithm::starts_with(id, "AUTO2:"))
      continue;

    // Intersect with target EPSG bounding box (latlon) if it is available

    auto x1 = geographicBoundingBox.xMin;
    auto x2 = geographicBoundingBox.xMax;
    auto y1 = geographicBoundingBox.yMin;
    auto y2 = geographicBoundingBox.yMax;

    const auto& epsg_box = ref.bbox;
    x1 = std::max(x1, epsg_box.west);
    x2 = std::min(x2, epsg_box.east);
    y1 = std::max(y1, epsg_box.south);
    y2 = std::min(y2, epsg_box.north);

    // Produce bbox only if there is overlap

    if (x1 < x2 && y1 < y2)
    {
      // Produce bbox only if projection succeeds

      const auto bbox = cached_project_box(ref.proj, x1, y1, x2, y2);
      if (bbox)
        projected_bbox.insert(std::make_pair(id, *bbox));
    }
  }
}

namespace
{
// The interval dimensions of a layer in capabilities
CTPP::CDT interval_dimension_cdt(const IntervalDimension& intervalDimension)
{
  CTPP::CDT interval_dimension_list(CTPP::CDT::ARRAY_VAL);
  CTPP::CDT interval_dimension_start(CTPP::CDT::HASH_VAL);

  interval_dimension_start["name"] = "interval_start";
  interval_dimension_start["units"] = "minute";
  interval_dimension_start["multiple_values"] = 0;
  interval_dimension_start["nearest_value"] = 0;
  interval_dimension_start["default"] = intervalDimension.getDefaultStartInterval();
  interval_dimension_start["value"] = intervalDimension.getStartIntervals();

  CTPP::CDT interval_dimension_end(CTPP::CDT::HASH_VAL);
  interval_dimension_end["name"] = "interval_end";
  interval_dimension_end["units"] = "minute";
  interval_dimension_end["multiple_values"] = 0;
  interval_dimension_end["nearest_value"] = 0;
  interval_dimension_end["default"] = intervalDimension.getDefaultEndInterval();
  interval_dimension_end["value"] = intervalDimension.getEndIntervals();

  interval_dimension_list.PushBack(interval_dimension_start);
  interval_dimension_list.PushBack(interval_dimension_end);
  return interval_dimension_list;
}

// The ensemble member dimension of a layer in capabilities
CTPP::CDT member_dimension_cdt(const MemberDimension& memberDimension)
{
  CTPP::CDT member_dimension_list(CTPP::CDT::ARRAY_VAL);
  CTPP::CDT member_dimension(CTPP::CDT::HASH_VAL);
  member_dimension["name"] = "member";
  member_dimension["units"] = "";
  member_dimension["multiple_values"] = 0;
  member_dimension["nearest_value"] = 0;
  member_dimension["default"] = memberDimension.getDefaultMember();
  member_dimension["value"] = memberDimension.getCapabilities();
  member_dimension_list.PushBack(member_dimension);
  return member_dimension_list;
}

// A bounding box entry in capabilities
CTPP::CDT bbox_cdt(const std::string& id, double minx, double miny, double maxx, double maxy)
{
  CTPP::CDT bb(CTPP::CDT::HASH_VAL);
  bb["crs"] = id;
  bb["minx"] = minx;
  bb["miny"] = miny;
  bb["maxx"] = maxx;
  bb["maxy"] = maxy;
  return bb;
}

// The bounding box of the layer in a reference. WMS 1.3.0 gives the coordinates in the axis
// order of the reference, as GetMap reads the BBOX: latitude or northing first for example in
// EPSG:4326 and EPSG:3035, longitude or easting first for example in CRS:84 and EPSG:3067.
CTPP::CDT crs_bbox_cdt(const std::string& id,
                       const SupportedReference& ref,
                       double west,
                       double south,
                       double east,
                       double north)
{
  if (ref.north_first)
    return bbox_cdt(id, south, west, north, east);
  return bbox_cdt(id, west, south, east, north);
}

CTPP::CDT crs_bbox_cdt(const std::string& id,
                       const SupportedReference& ref,
                       const Spine::BoundingBox& box)
{
  return crs_bbox_cdt(id, ref, box.xMin, box.yMin, box.xMax, box.yMax);
}

CTPP::CDT crs_bbox_cdt(const std::string& id, const SupportedReference& ref, const Fmi::BBox& box)
{
  return crs_bbox_cdt(id, ref, box.west, box.south, box.east, box.north);
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Add the name, title, abstract and other base information of the layer
 */
// ----------------------------------------------------------------------

void Layer::addBaseInfo(CTPP::CDT& layer,
                        const std::string& language,
                        const std::string& defaultLanguage) const
{
  // Layer name, title and abstract
  if (!name.empty())
    layer["name"] = name;
  if (title)
    layer["title"] = Dali::decodeXmlEntities(title->translate(language, defaultLanguage));
  if (abstract)
    layer["abstract"] = Dali::decodeXmlEntities(abstract->translate(language, defaultLanguage));
  if (opaque == 1)
    layer["opaque"] = *opaque;
  if (queryable == 1)
    layer["queryable"] = *queryable;
  if (cascaded == 1)
    layer["cascaded"] = *cascaded;
  if (no_subsets == 1)
    layer["no_subsets"] = *no_subsets;
  if (fixed_width)
    layer["fixed_width"] = *fixed_width;
  if (fixed_height)
    layer["fixed_height"] = *fixed_height;
  if (keywords)
  {
    CTPP::CDT kwords(CTPP::CDT::ARRAY_VAL);
    for (const auto& kword : *keywords)
      kwords.PushBack(kword);
    layer["keyword"] = kwords;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the CRS list and the bounding boxes of the layer
 */
// ----------------------------------------------------------------------

void Layer::addCrsInfo(CTPP::CDT& layer) const
{
  CTPP::CDT layer_crs_list(CTPP::CDT::ARRAY_VAL);
  CTPP::CDT layer_bbox_list(CTPP::CDT::ARRAY_VAL);

  for (const auto& id_ref : refs)
  {
    const auto& id = id_ref.first;
    const auto& ref = id_ref.second;

    if (!isValidCRS(id))
      continue;

    if (ref.geographic)
    {
      layer_crs_list.PushBack(id);
      layer_bbox_list.PushBack(crs_bbox_cdt(id, ref, geographicBoundingBox));
    }
    else
    {
      auto pos = projected_bbox.find(id);

      if (pos != projected_bbox.end())
      {
        // Acceptable CRS
        layer_crs_list.PushBack(id);
        layer_bbox_list.PushBack(crs_bbox_cdt(id, ref, pos->second));
      }

      // No bbox provided for AUTO2 projections, just the CRS name
      else if (boost::algorithm::starts_with(id, "AUTO2:"))
        layer_crs_list.PushBack(id);
    }
  }

  if (layer_crs_list.Size() > 0)
  {
    layer["crs"] = layer_crs_list;
    layer["bounding_box"] = layer_bbox_list;
  }
}

std::optional<CTPP::CDT> Layer::getLayerBaseInfo(const std::string& language,
                                                 const std::string& defaultLanguage,
                                                 bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    // Layer name, title and abstract
    addBaseInfo(layer, language, defaultLanguage);

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getGeographicBoundingBoxInfo(bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    // Layer geographic bounding boxes
    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    CTPP::CDT layer_bbox(CTPP::CDT::HASH_VAL);
    set_longitude_range(layer_bbox, geographicBoundingBox.xMin, geographicBoundingBox.xMax);
    layer_bbox["south_bound_latitude"] = clamp_latitude(geographicBoundingBox.yMin);
    layer_bbox["north_bound_latitude"] = clamp_latitude(geographicBoundingBox.yMax);
    layer["ex_geographic_bounding_box"] = layer_bbox;

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getProjectedBoundingBoxInfo(bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    // Layer CRS list and their bounding boxes
    if (!refs.empty())
    {
      CTPP::CDT layer_crs_list(CTPP::CDT::ARRAY_VAL);
      CTPP::CDT layer_bbox_list(CTPP::CDT::ARRAY_VAL);

      for (const auto& id_ref : refs)
      {
        const auto& id = id_ref.first;
        const auto& ref = id_ref.second;

        if (!isValidCRS(id))
          continue;

        if (ref.geographic)
        {
          layer_crs_list.PushBack(id);
          layer_bbox_list.PushBack(crs_bbox_cdt(id, ref, geographicBoundingBox));
        }
        else
        {
          auto pos = projected_bbox.find(id);

          if (pos != projected_bbox.end())
          {
            // Acceptable CRS
            layer_crs_list.PushBack(id);
            layer_bbox_list.PushBack(crs_bbox_cdt(id, ref, pos->second));
          }
          // No bbox provided for AUTO2 projections, just the CRS name
          else if (boost::algorithm::starts_with(id, "AUTO2:"))
            layer_crs_list.PushBack(id);
        }
      }

      if (layer_crs_list.Size() > 0)
      {
        layer["crs"] = layer_crs_list;
        layer["bounding_box"] = layer_bbox_list;
      }
    }
    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::pair<std::optional<Fmi::DateTime>, std::optional<Fmi::DateTime>>
Layer::getLimitedCapabilitiesInterval(const std::optional<Fmi::DateTime>& starttime,
                                      const std::optional<Fmi::DateTime>& endtime) const
{
  auto now = Fmi::SecondClock::universal_time();

  auto t1 = starttime;
  auto t2 = endtime;

  if (capabilities_start)
  {
    auto alt1 = now - *capabilities_start;
    if (!t1)
      t1 = alt1;
    else
      t1 = std::max(*t1, alt1);
  }
  if (capabilities_end)
  {
    auto alt2 = now + *capabilities_end;
    if (!t2)
      t2 = alt2;
    else
      t2 = std::min(*t2, alt2);
  }
  return {t1, t2};
}

namespace
{
// The time dimension of a layer in capabilities
CTPP::CDT time_dimension_cdt(const TimeDimension& td, const std::string& dim_string)
{
  CTPP::CDT layer_dimension(CTPP::CDT::HASH_VAL);
  layer_dimension["name"] = "time";
  layer_dimension["units"] = "ISO8601";
  layer_dimension["multiple_values"] = 0;
  layer_dimension["nearest_value"] = 0;
  layer_dimension["current"] = (td.currentValue() ? 1 : 0);
  // The time used if the request has none
  const auto default_time = td.mostCurrentTime();
  if (td.currentValue() && !default_time.is_not_a_date_time())
    layer_dimension["default"] = Fmi::to_iso_extended_string(default_time) + "Z";
  layer_dimension["value"] = dim_string;
  return layer_dimension;
}

// The reference time dimension listing the available origin times
CTPP::CDT origintimes_dimension_cdt(const std::vector<Fmi::DateTime>& origintimes)
{
  CTPP::CDT reference_time_dimension(CTPP::CDT::HASH_VAL);
  StepTimeDimension orgintimesDimension(origintimes);
  reference_time_dimension["name"] = "reference_time";
  reference_time_dimension["units"] = "ISO8601";
  reference_time_dimension["multiple_values"] = 0;
  reference_time_dimension["nearest_value"] = 0;
  reference_time_dimension["current"] = 1;
  reference_time_dimension["default"] =
      (Fmi::to_iso_extended_string(orgintimesDimension.mostCurrentTime()) + "Z");
  std::optional<Fmi::DateTime> t;
  reference_time_dimension["value"] = orgintimesDimension.getCapabilities(false, t, t);
  return reference_time_dimension;
}
}  // namespace

std::optional<CTPP::CDT> Layer::getTimeDimensionInfo(
    bool multiple_intervals,
    const std::optional<Fmi::DateTime>& starttime,
    const std::optional<Fmi::DateTime>& endtime,
    const std::optional<Fmi::DateTime>& reference_time,
    bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    auto [time1, time2] = getLimitedCapabilitiesInterval(starttime, endtime);

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    CTPP::CDT layer_dimension_list(CTPP::CDT::ARRAY_VAL);
    if (timeDimensions)
    {
      if (reference_time)
      {
        // Show time dimension of reference time

        if (timeDimensions->origintimeOK(*reference_time))
        {
          const TimeDimension& td = timeDimensions->getTimeDimension(*reference_time);
          auto dim_string = td.getCapabilities(multiple_intervals, time1, time2);
          if (dim_string.empty())
            return {};

          CTPP::CDT layer_dimension = time_dimension_cdt(td, dim_string);
          CTPP::CDT reference_time_dimension(CTPP::CDT::HASH_VAL);
          reference_time_dimension["name"] = "reference_time";
          reference_time_dimension["units"] = "ISO8601";
          reference_time_dimension["multiple_values"] = 0;
          reference_time_dimension["nearest_value"] = 0;
          reference_time_dimension["value"] = Fmi::to_iso_extended_string(*reference_time) + "Z";
          layer_dimension_list.PushBack(layer_dimension);
          layer_dimension_list.PushBack(reference_time_dimension);
        }
      }
      else
      {
        const TimeDimension& td = timeDimensions->getDefaultTimeDimension();
        auto dim_string = td.getCapabilities(multiple_intervals, time1, time2);
        if (dim_string.empty())
          return {};

        layer_dimension_list.PushBack(time_dimension_cdt(td, dim_string));
        const std::vector<Fmi::DateTime>& origintimes = timeDimensions->getOrigintimes();
        bool showOrigintimes = !origintimes.empty() && !origintimes.front().is_not_a_date_time();
        if (showOrigintimes)
          layer_dimension_list.PushBack(origintimes_dimension_cdt(origintimes));
      }
    }

    if (layer_dimension_list.Size() > 0)
      layer["time_dimension"] = layer_dimension_list;

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getIntervalDimensionInfo(bool show_hidden) const
{
  try
  {
    if ((hidden && !show_hidden) || !intervalDimension)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);
    layer["interval_dimension"] = interval_dimension_cdt(*intervalDimension);

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getReferenceDimensionInfo(bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    CTPP::CDT layer_dimension_list(CTPP::CDT::ARRAY_VAL);
    if (timeDimensions)
    {
      CTPP::CDT reference_time_dimension(CTPP::CDT::HASH_VAL);
      const std::vector<Fmi::DateTime>& origintimes = timeDimensions->getOrigintimes();
      bool showOrigintimes = !origintimes.empty() && !origintimes.front().is_not_a_date_time();
      if (showOrigintimes)
      {
        StepTimeDimension orgintimesDimension(timeDimensions->getOrigintimes());
        reference_time_dimension["name"] = "reference_time";
        reference_time_dimension["units"] = "ISO8601";
        reference_time_dimension["multiple_values"] = 0;
        reference_time_dimension["nearest_value"] = 0;
        reference_time_dimension["current"] = 1;
        reference_time_dimension["default"] =
            (Fmi::to_iso_extended_string(orgintimesDimension.mostCurrentTime()) + "Z");
        std::optional<Fmi::DateTime> t;
        reference_time_dimension["value"] = orgintimesDimension.getCapabilities(false, t, t);
        layer_dimension_list.PushBack(reference_time_dimension);
      }
    }

    if (layer_dimension_list.Size() > 0)
      layer["time_dimension"] = layer_dimension_list;

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getMemberDimensionInfo(bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);
    if (memberDimension)
      layer["member_dimension"] = member_dimension_cdt(*memberDimension);
    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate member dimension capabilities!");
  }
}

std::optional<CTPP::CDT> Layer::getElevationDimensionInfo(bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);
    CTPP::CDT layer_dimension_list(CTPP::CDT::ARRAY_VAL);

    if (elevationDimension && elevationDimension->isOK())
    {
      CTPP::CDT layer_dimension(CTPP::CDT::HASH_VAL);
      layer_dimension["name"] = "elevation";
      layer_dimension["units"] = elevationDimension->getLevelName();
      layer_dimension["unit_symbol"] = elevationDimension->getUnitSymbol();
      layer_dimension["multiple_values"] = 0;
      layer_dimension["nearest_value"] = 0;
      layer_dimension["default"] = elevationDimension->getDefaultElevation();
      layer_dimension["value"] = elevationDimension->getCapabilities();
      layer_dimension_list.PushBack(layer_dimension);
    }

    if (layer_dimension_list.Size() > 0)
      layer["elevation_dimension"] = layer_dimension_list;

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::optional<CTPP::CDT> Layer::getStyleInfo(const std::string& language,
                                             const std::string& defaultLanguage,
                                             bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    // Layer styles
    if (!itsStyles.empty())
    {
      CTPP::CDT layer_style_list(CTPP::CDT::ARRAY_VAL);
      for (const auto& style : itsStyles)
        layer_style_list.PushBack(style.second.getCapabilities(language, defaultLanguage));

      if (layer_style_list.Size() > 0)
        layer["style"] = layer_style_list;
    }

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

std::vector<Layer::DimensionValue> Layer::defaultDimensionValues() const
{
  try
  {
    std::vector<DimensionValue> ret;

    if (timeDimensions)
    {
      const auto& origintimes = timeDimensions->getOrigintimes();
      if (!origintimes.empty() && !origintimes.front().is_not_a_date_time())
        ret.push_back(
            {"reference_time",
             Fmi::to_iso_extended_string(StepTimeDimension(origintimes).mostCurrentTime()) + "Z",
             "ISO8601"});
    }

    if (elevationDimension && elevationDimension->isOK())
      ret.push_back({"elevation",
                     elevationDimension->getDefaultElevation(),
                     elevationDimension->getUnitSymbol()});

    if (intervalDimension)
    {
      ret.push_back({"interval_start", intervalDimension->getDefaultStartInterval(), "minute"});
      ret.push_back({"interval_end", intervalDimension->getDefaultEndInterval(), "minute"});
    }

    if (memberDimension)
      ret.push_back({"member", Fmi::to_string(memberDimension->getDefaultMember()), ""});

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to establish the default dimension values");
  }
}

const std::shared_ptr<TimeDimensions>& Layer::getTimeDimensions() const
{
  return timeDimensions;
}

std::optional<CTPP::CDT> Layer::generateGetCapabilities(
    bool multiple_intervals,
    bool show_hidden,
    const Engine::Gis::Engine& /* gisengine */,
    const std::string& language,
    const std::string& defaultLanguage,
    const std::optional<Fmi::DateTime>& starttime,
    const std::optional<Fmi::DateTime>& endtime,
    const std::optional<Fmi::DateTime>& /* reference_time */)
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    // std::cout << "________________________________________________________\n" << *this <<
    // '\n';

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);

    // Layer dimensions handled first in case there is nothing available

    if (timeDimensions)
    {
      auto [time1, time2] = getLimitedCapabilitiesInterval(starttime, endtime);

      const TimeDimension& td = timeDimensions->getDefaultTimeDimension();

      auto dim_string = td.getCapabilities(multiple_intervals, time1, time2);
      if (dim_string.empty())
        return {};

      CTPP::CDT layer_dimension_list(CTPP::CDT::ARRAY_VAL);
      layer_dimension_list.PushBack(time_dimension_cdt(td, dim_string));

      const std::vector<Fmi::DateTime>& origintimes = timeDimensions->getOrigintimes();
      bool showOrigintimes = !origintimes.empty() && !origintimes.front().is_not_a_date_time();
      if (showOrigintimes)
        layer_dimension_list.PushBack(origintimes_dimension_cdt(origintimes));

      layer["time_dimension"] = layer_dimension_list;
    }

    if (intervalDimension)
      layer["interval_dimension"] = interval_dimension_cdt(*intervalDimension);

    // isOK() is false for a single surface level "0", which is no dimension a
    // client could select anything from; getElevationDimensionInfo() applies
    // the same rule.
    if (elevationDimension && elevationDimension->isOK())
    {
      CTPP::CDT layer_dimension(CTPP::CDT::HASH_VAL);

      layer_dimension["name"] = "elevation";
      layer_dimension["units"] = elevationDimension->getUnitSymbol();
      layer_dimension["level_name"] = elevationDimension->getLevelName();
      layer_dimension["multiple_values"] = "0";
      layer_dimension["nearest_value"] = "0";
      layer_dimension["default"] = elevationDimension->getDefaultElevation();
      // layer_dimension["current"] = "0";
      layer_dimension["value"] = elevationDimension->getCapabilities();

      // A list like the other dimensions and getElevationDimensionInfo()
      CTPP::CDT layer_dimension_list(CTPP::CDT::ARRAY_VAL);
      layer_dimension_list.PushBack(layer_dimension);
      layer["elevation_dimension"] = layer_dimension_list;
    }

    if (memberDimension)
      layer["member_dimension"] = member_dimension_cdt(*memberDimension);

    // Layer name, title and abstract
    addBaseInfo(layer, language, defaultLanguage);

    // Layer geographic bounding boxes

    CTPP::CDT layer_bbox(CTPP::CDT::HASH_VAL);
    set_longitude_range(layer_bbox, geographicBoundingBox.xMin, geographicBoundingBox.xMax);
    layer_bbox["south_bound_latitude"] = clamp_latitude(geographicBoundingBox.yMin);
    layer_bbox["north_bound_latitude"] = clamp_latitude(geographicBoundingBox.yMax);
    layer["ex_geographic_bounding_box"] = layer_bbox;

    // Layer CRS list and their bounding boxes

    if (!refs.empty())
      addCrsInfo(layer);

    // Layer attribution

#if 0
    {
      CTPP::CDT layer_attribution(CTPP::CDT::HASH_VAL);
      layer_attribution["title"] = "";
      layer_attribution["online_resource"] = "http://www.www.www";
      CTPP::CDT layer_attribution_logo_url(CTPP::CDT::HASH_VAL);
      layer_attribution_logo_url["width"] = 0;
      layer_attribution_logo_url["height"] = 0;
      layer_attribution_logo_url["format"] = "png";
      layer_attribution_logo_url["online_resource"] = "http://www.www.www/logo.png";
      layer_attribution["logo_url"] = layer_attribution_logo_url;
      layer["attribution"] = layer_attribution;
    }
#endif

    // Layer authority URL

#if 0
    {
      CTPP::CDT layer_authority_url_list(CTPP::CDT::ARRAY_VAL);

      CTPP::CDT layer_authority_url(CTPP::CDT::HASH_VAL);
      layer_authority_url["name"] = "FMI";
      layer_authority_url["online_resource"] = "http://www.www.www";
      layer_authority_url_list.PushBack(layer_authority_url);

      // Insert more authorities here if desired

      layer["authority_url"] = layer_authority_url_list;
    }
#endif

    // Layer identifier

#if 0
    {
      CTPP::CDT layer_identifier_list(CTPP::CDT::ARRAY_VAL);

      CTPP::CDT layer_identifier(CTPP::CDT::HASH_VAL);
      layer_identifier["authority"] = "FMI";
      layer_identifier["value"] = "foo bar";
      layer_identifier_list.PushBack(layer_identifier);

      // Insert more identifiers here if desired

      layer["identifier"] = layer_identifier_list;
    }
#endif

    // Layer metadata URL

#if 0
    {
      CTPP::CDT layer_metadata_url_list(CTPP::CDT::ARRAY_VAL);

      CTPP::CDT layer_metadata_url(CTPP::CDT::HASH_VAL);
      layer_metadata_url["type"] = "XML";
      layer_metadata_url["format"] = "XML";
      layer_metadata_url["online_resource"] = "http://www.www.www";
      layer_metadata_url_list.PushBack(layer_metadata_url);

      // Insert more metadata sources here if desired

      layer["metadata_url"] = layer_metadata_url_list;
    }
#endif

    // Layer data URL

#if 0
    {
      CTPP::CDT layer_data_url_list(CTPP::CDT::ARRAY_VAL);

      CTPP::CDT layer_data_url(CTPP::CDT::HASH_VAL);
      layer_data_url["type"] = "XML";
      layer_data_url["format"] = "XML";
      layer_data_url["online_resource"] = "http://www.www.www";
      layer_data_url_list.PushBack(layer_data_url);

      // Insert more data sources here if desired

      layer["data_url"] = layer_data_url_list;
    }
#endif

    // Layer styles
    if (!itsStyles.empty())
    {
      CTPP::CDT layer_style_list(CTPP::CDT::ARRAY_VAL);

      for (const auto& item : itsStyles)
        layer_style_list.PushBack(item.second.getCapabilities(language, defaultLanguage));

      if (layer_style_list.Size() > 0)
        layer["style"] = layer_style_list;
    }

    // Layer scale denominators

#if 0
    // NOT IMPLEMENTED
    layer["min_scale_denominator"] = 1;
    layer["max_scale_denominator"] = 1;
#endif

    return layer;
  }
  catch (const Fmi::Exception& wmsException)
  {
    throw Fmi::Exception::Trace(BCP,
                                "Failed to generate GetCapabilities response for layer '" + name +
                                    "' " + wmsException.what());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate capabilities for the layer!");
  }
}

Json::Value Layer::parseJsonString(const std::string& theJsonString)
{
  Json::Value json;

  std::unique_ptr<Json::CharReader> reader(charreaderbuilder.newCharReader());
  std::string errors;
  if (!reader->parse(
          theJsonString.c_str(), theJsonString.c_str() + theJsonString.size(), &json, &errors))
    throw Fmi::Exception(BCP, "Legend template file parsing failed!")
        .addParameter("Message", errors);

  return json;
}

void Layer::setCustomer(const std::string& c)
{
  customer = c;

  std::map<std::string, Json::Value> legends =
      readLegendFiles(config.getDaliConfig().rootDirectory(true), config.getJsonCache(), customer);
  std::string missingTemplateFiles;
  if (legends.find("symbol") == legends.end())
    missingTemplateFiles += "symbol.json";
  if (legends.find("isoband") == legends.end())
    missingTemplateFiles += ",isoband.json";
  if (legends.find("isoline") == legends.end())
    missingTemplateFiles += ",isoline.json";
  if (!missingTemplateFiles.empty())
  {
    if (missingTemplateFiles.at(0) == ',')
      missingTemplateFiles = missingTemplateFiles.substr(1);

    throw Fmi::Exception(BCP, "Missing legend template file(s): " + missingTemplateFiles + "!");
  }
}

void Layer::setDefaultElevation(int level)
{
  if (elevationDimension)
    elevationDimension->setDefaultElevation(level);
}

bool Layer::identicalGeographicBoundingBox(const Layer& layer) const
{
  return geographicBoundingBox == layer.geographicBoundingBox;
}

bool Layer::identicalProjectedBoundingBox(const Layer& layer) const
{
  for (const auto& item : projected_bbox)
  {
    if (layer.projected_bbox.find(item.first) == layer.projected_bbox.end())
      return false;
    const Fmi::BBox& bbox1 = item.second;
    const Fmi::BBox& bbox2 = layer.projected_bbox.at(item.first);
    if (bbox1.west != bbox2.west || bbox1.east != bbox2.east || bbox1.south != bbox2.south ||
        bbox1.north != bbox2.north)
      return false;
  }

  return true;
}

bool Layer::identicalTimeDimension(const Layer& layer) const
{
  // If both are nullptr -> identical
  if (layer.timeDimensions == nullptr && timeDimensions == nullptr)
    return true;

  // If one is nullptr -> not identical
  if (layer.timeDimensions == nullptr || timeDimensions == nullptr)
    return false;

  return layer.timeDimensions->isIdentical(*timeDimensions);
}

bool Layer::identicalElevationDimension(const Layer& layer) const
{
  // If both are nullptr -> identical
  if (layer.elevationDimension == nullptr && elevationDimension == nullptr)
    return true;

  // If one is nullptr -> not identical
  if (layer.elevationDimension == nullptr || elevationDimension == nullptr)
    return false;

  return layer.elevationDimension->isIdentical(*elevationDimension);
}

bool Layer::identicalKeywords(const Layer& layer) const
{
  // Both have no keywords
  if (!keywords && !layer.keywords)
    return true;
  // One has keywords, the other doesn't
  if (!keywords || !layer.keywords)
    return false;
  // Both have keywords: compare sets
  return *keywords == *layer.keywords;
}

// Returns only the CRS entries (and their projected bboxes) that are
// absent from or different in `inherited`.  This lets a child layer
// emit only what changes rather than the full list.
//
// Rules:
//   • A CRS present in `inherited` with an identical bbox  → omitted
//   • A CRS present in `inherited` with a different bbox   → emitted (override)
//   • A CRS not present in `inherited` at all              → emitted (new)
//   • Returns {} when nothing differs (fully inherited)
namespace
{
bool identical_bbox(const Fmi::BBox& mb, const Fmi::BBox& ib)
{
  return (mb.west == ib.west && mb.east == ib.east && mb.south == ib.south && mb.north == ib.north);
}
}  // namespace

// True if the layer has an identical projected bounding box for the CRS
bool Layer::hasIdenticalProjectedBBox(const std::string& id, const Fmi::BBox& bbox) const
{
  auto pos = projected_bbox.find(id);
  return (pos != projected_bbox.end() && identical_bbox(bbox, pos->second));
}

std::optional<CTPP::CDT> Layer::getProjectedBoundingBoxDelta(const Layer& inherited, bool show_hidden) const
{
  try
  {
    if (hidden && !show_hidden)
      return {};

    CTPP::CDT layer(CTPP::CDT::HASH_VAL);
    CTPP::CDT delta_crs_list(CTPP::CDT::ARRAY_VAL);
    CTPP::CDT delta_bbox_list(CTPP::CDT::ARRAY_VAL);

    for (const auto& id_ref : refs)
    {
      const auto& id = id_ref.first;
      const auto& ref = id_ref.second;

      if (!isValidCRS(id))
        continue;

      // ---- Check what the inherited layer has for this CRS ----

      // Is the CRS even valid in the inherited layer?
      bool inherited_has_crs = inherited.isValidCRS(id);

      if (ref.geographic)
      {
        // Geographic CRS: compare the geographic bbox
        bool same = inherited_has_crs && inherited.identicalGeographicBoundingBox(*this);
        if (same)
          continue;  // fully inherited, skip

        delta_crs_list.PushBack(id);
        delta_bbox_list.PushBack(crs_bbox_cdt(id, ref, geographicBoundingBox));
      }
      else if (boost::algorithm::starts_with(id, "AUTO2:"))
      {
        // AUTO2: no bbox, just the CRS name; skip if already inherited
        if (inherited_has_crs)
          continue;
        delta_crs_list.PushBack(id);
      }
      else
      {
        auto my_pos = projected_bbox.find(id);
        if (my_pos == projected_bbox.end())
          continue;  // we have no bbox for it either way

        if (inherited_has_crs && inherited.hasIdenticalProjectedBBox(id, my_pos->second))
          continue;  // identical bbox — fully inherited, skip

        // New or changed — include in delta
        delta_crs_list.PushBack(id);
        delta_bbox_list.PushBack(crs_bbox_cdt(id, ref, my_pos->second));
      }
    }

    if (delta_crs_list.Size() == 0)
      return {};  // nothing new to say

    layer["crs"] = delta_crs_list;
    layer["bounding_box"] = delta_bbox_list;
    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to generate projected bbox delta for layer!");
  }
}

// When external legend file used this is called to set dimension
void Layer::setLegendDimension(const Layer& legendLayer, const std::string& styleLayerName)
{
  for (auto& style : itsStyles)
  {
    if (styleLayerName != style.first)
      continue;
    if (legendLayer.getWidth() && legendLayer.getHeight())
    {
      style.second.legend_url.online_resource +=
          ("&amp;width=" + Fmi::to_string(*legendLayer.getWidth()) +
           "&amp;height=" + Fmi::to_string(*legendLayer.getHeight()));
      style.second.legend_url.width = Fmi::to_string(*legendLayer.getWidth());
      style.second.legend_url.height = Fmi::to_string(*legendLayer.getHeight());
    }
    else
    {
      // If width, height are NOT given in separate legend file, use default 10
      style.second.legend_url.online_resource += ("&amp;width=10&amp;height=10");
      style.second.legend_url.width = "10";
      style.second.legend_url.height = "10";
    }
  }
}

void Layer::setProductFile(const std::string& theProductFile)
{
  productFile = theProductFile;

  // Save modification time of product file
  std::error_code ec;
  const std::time_t modtime = Fmi::last_write_time(productFile, ec);
  if (!ec)
    itsProductFileModificationTime = Fmi::date_time::from_time_t(modtime);
}

const Fmi::DateTime& Layer::modificationTime() const
{
  return itsProductFileModificationTime;
}

void Layer::addIntervalDimension(int interval_start, int interval_end, bool interval_default)
{
  if (!intervalDimension)
    intervalDimension =
        std::make_shared<IntervalDimension>(interval_start, interval_end, interval_default);
  else
    intervalDimension->addInterval(interval_start, interval_end, interval_default);
}

std::pair<std::string, std::string> Layer::getDefaultInterval() const
{
  std::pair<std::string, std::string> ret{"", ""};

  if (intervalDimension)
  {
    ret.first = intervalDimension->getDefaultStartInterval();
    ret.second = intervalDimension->getDefaultEndInterval();
  }

  return ret;
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
