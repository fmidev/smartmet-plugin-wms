//======================================================================
#include "SymbolLayer.h"
#include "AggregationUtility.h"
#include "Attributes.h"
#include "Config.h"
#include "DataTile.h"
#include "GridDataGeoTiff.h"
#include "GridQueryTools.h"
#include "Hash.h"
#include "Iri.h"
#include "JsonTools.h"
#include "Layer.h"
#include "MapboxVectorTile.h"
#include "ObservationReader.h"
#include "PointData.h"
#include "Projection.h"
#include "Select.h"
#include "State.h"
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/grid/Engine.h>
#include <engines/querydata/ParameterOptions.h>
#include <fmt/printf.h>
#include <gis/CoordinateTransformation.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/Query.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/common/Typedefs.h>
#include <grid-files/grid/GridValue.h>
#include <grid-files/grid/GridValueList.h>
#include <grid-files/grid/Typedefs.h>
#include <json/value.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeFormatter.h>
#include <newbase/NFmiGlobals.h>
#include <newbase/NFmiMetTime.h>
#include <newbase/NFmiPoint.h>
#include <spine/Location.h>
#include <spine/Parameter.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeries.h>
#include <algorithm>
#include <cstring>
#include <locale>
#include <map>
#include <memory>
#include <ogr_geometry.h>
#include <utility>
#include <variant>

namespace Fmi
{
class Box;
}  // namespace Fmi

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{

// ----------------------------------------------------------------------
/*!
 * \brief Holder for data values
 */
// ----------------------------------------------------------------------

using PointValues = std::vector<PointData>;

// ----------------------------------------------------------------------
/*!
 * \brief Forecast reader
 */
// ----------------------------------------------------------------------

PointValues read_forecasts(const SymbolLayer& layer,
                           const Engine::Querydata::Q& q,
                           const Fmi::SpatialReference& crs,
                           const Fmi::Box& box,
                           const Fmi::DateTime& valid_time,
                           const State& state)
{
  try
  {
    // Generate the coordinates for the symbols

    const bool forecast_mode = true;
    auto points = layer.positions->getPoints(q, crs, box, forecast_mode, state);

    // querydata API for value() sucks

    std::optional<Spine::Parameter> param;
    if (layer.param_funcs)
      param = layer.param_funcs->parameter;

    std::shared_ptr<Fmi::TimeFormatter> timeformatter(Fmi::TimeFormatter::create("iso"));
    Fmi::LocalDateTime localdatetime(valid_time, Fmi::TimeZonePtr::utc);

    PointValues pointvalues;
    const auto& mylocale = std::locale::classic();
    NFmiPoint dummy;

    std::size_t counter = 0;
    for (const auto& point : points)
    {
      if ((++counter & 255) == 0)
        Fmi::check_cancelled();
      if (!layer.inside(box, point.x, point.y))
        continue;

      if (layer.symbols.empty())
      {
        PointData missingvalue{point, kFloatMissing};
        pointvalues.push_back(missingvalue);
      }
      else
      {
        Spine::Location loc(point.latlon.X(), point.latlon.Y());

        // Q API SUCKS!!
        Engine::Querydata::ParameterOptions options(
            *param, "", loc, "", "", *timeformatter, "", "", mylocale, "", false, 0, dummy);

        TS::Value result =
            AggregationUtility::get_qengine_value(q, options, localdatetime, layer.param_funcs);

        // auto result = q->value(options, localdatetime);
        if (const double* ptr = std::get_if<double>(&result))
        {
          double tmp = *ptr;
          pointvalues.emplace_back(point, tmp);
        }
        else if (const int* ptr = std::get_if<int>(&result))
        {
          double tmp = *ptr;
          pointvalues.emplace_back(point, tmp);
        }
        else
        {
          PointData missingvalue{point, kFloatMissing};
          pointvalues.push_back(missingvalue);
        }
      }
    }
    return pointvalues;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Grid Forecast reader
 */
// ----------------------------------------------------------------------

PointValues read_gridForecasts(const SymbolLayer& layer,
                               const Engine::Grid::Engine* /* gridEngine */,
                               const QueryServer::Query& query,
                               const Fmi::SpatialReference& crs,
                               const Fmi::Box& box,
                               const Fmi::DateTime& /* valid_time */,
                               const State& state)
{
  try
  {
    // Generate the coordinates for the symbols

    const bool forecast_mode = true;
    auto points = layer.positions->getPoints(nullptr, crs, box, forecast_mode, state);

    PointValues pointvalues;
    T::GridValueList* values = nullptr;
    for (const auto& param : query.mQueryParameterList)
    {
      for (const auto& val : param.mValueList)
      {
        if (val->mValueList.getLength() == points.size())
          values = &val->mValueList;
      }
    }

    if (layer.symbols.empty())
    {
      for (const auto& point : points)
      {
        if (layer.inside(box, point.x, point.y))
          pointvalues.emplace_back(point, kFloatMissing);
      }
    }
    else if (values && values->getLength())
    {
      uint len = values->getLength();
      for (uint t = 0; t < len; t++)
      {
        T::GridValue* rec = values->getGridValuePtrByIndex(t);
        auto point = points[t];

        // Points outside the image and its margins are skipped, as with querydata
        if (!layer.inside(box, point.x, point.y))
          continue;

        if (rec->mValue != ParamValueMissing)
          pointvalues.emplace_back(point, rec->mValue);
        else
          pointvalues.emplace_back(point, kFloatMissing);
      }
    }

    return pointvalues;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void SymbolLayer::init(Json::Value& theJson,
                       const State& theState,
                       const Config& theConfig,
                       const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Symbol-layer JSON is not a JSON object");

    // Must be extracted before Layer::init which accepts only a single parameter name
    sources.init(theJson);

    Layer::init(theJson, theState, theConfig, theProperties);

    // Extract member values

    JsonTools::remove_string(paraminfo.parameter, theJson, "parameter");
    if (!sources.empty())
      paraminfo.parameter = sources.sources.front().parameter;
    if (!paraminfo.parameter.empty() && paraminfo.producer &&
        !isFlashOrMobileProducer(*paraminfo.producer))
    {
      try
      {
        param_funcs = TS::ParameterFactory::instance().parseNameAndFunctions(paraminfo.parameter);
      }
      catch (...)
      {
      }
    }

    auto json = JsonTools::remove(theJson, "positions");
    if (!json.isNull())
    {
      positions = Positions{};
      positions->init(json, theConfig);
    }

    JsonTools::remove_int(minvalues, theJson, "minvalues");
    JsonTools::remove_string(symbol, theJson, "symbol");
    JsonTools::remove_double(scale, theJson, "scale");
    JsonTools::remove_int(dx, theJson, "dx");
    JsonTools::remove_int(dy, theJson, "dy");

    json = JsonTools::remove(theJson, "symbols");
    if (!json.isNull())
      JsonTools::extract_array("symbols", symbols, json, theConfig);

    point_value_options.init(theJson);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Create the use tag of the symbol for the value at the point
 *
 * Returns false if there is no symbol for the value.
 */
// ----------------------------------------------------------------------

bool SymbolLayer::symbolTag(CTPP::CDT& theGlobals,
                            CTPP::CDT& tag_cdt,
                            State& theState,
                            const Positions::Point& point,
                            double value) const
{
  tag_cdt["start"] = "<use";
  tag_cdt["end"] = "/>";

  std::string iri;

  if (symbol)
    iri = *symbol;

  // librsvg cannot handle scale + transform, must move former into latter
  std::optional<double> rescale;

  if (!symbols.empty())
  {
    auto selection = Select::attribute(symbols, value);
    if (selection)
    {
      if (selection->symbol)
        iri = *selection->symbol;

      auto scaleattr = selection->attributes.remove("scale");
      if (scaleattr)
        rescale = Fmi::stod(*scaleattr);

      theState.addAttributes(theGlobals, tag_cdt, selection->attributes);
    }
  }

  if (iri.empty())
    return false;

  std::string IRI = Iri::normalize(iri);
  if (theState.addId(IRI))
    theGlobals["includes"][iri] = theState.getSymbol(iri);

  // Lack of CSS3 transform support forces us to use a direct transformation
  // which may override user settings
  tag_cdt["attributes"]["xlink:href"] = "#" + IRI;

  int x = point.x + point.dx + (dx ? *dx : 0);
  int y = point.y + point.dy + (dy ? *dy : 0);

  std::string tmp = fmt::sprintf("translate(%d,%d)", x, y);

  double newscale = (scale ? *scale : 1.0) * (rescale ? *rescale : 1.0);
  if (newscale != 1.0)
    tmp += fmt::sprintf(" scale(%g)", newscale);

  tag_cdt["attributes"]["transform"] = tmp;
  return true;
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the symbols of the grid values, returns the number of valid values
 */
// ----------------------------------------------------------------------

int SymbolLayer::addGridSymbols(CTPP::CDT& theGlobals,
                                CTPP::CDT& group_cdt,
                                State& theState,
                                const std::vector<PointData>& pointvalues,
                                double xmultiplier,
                                double xoffset) const
{
  int valid_count = 0;

  std::size_t counter = 0;
  for (const auto& pointvalue : pointvalues)
  {
    if ((++counter & 255) == 0)
      Fmi::check_cancelled();
    const auto& point = pointvalue.point();

    float value = pointvalue[0];

    if (value != kFloatMissing)
    {
      ++valid_count;
      value = xmultiplier * value + xoffset;
    }

    // Start generating the hash

    CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
    if (!symbolTag(theGlobals, tag_cdt, theState, point, value))
      continue;

    group_cdt["tags"].PushBack(tag_cdt);
  }
  return valid_count;
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the symbols of the values, returns the number of valid values
 */
// ----------------------------------------------------------------------

int SymbolLayer::addSymbols(CTPP::CDT& theGlobals,
                            CTPP::CDT& group_cdt,
                            State& theState,
                            const std::vector<PointData>& pointvalues,
                            double xmultiplier,
                            double xoffset,
                            const Fmi::TimePeriod& valid_time_period) const
{
  int valid_count = 0;

  std::size_t counter = 0;
  for (const auto& pointvalue : pointvalues)
  {
    if ((++counter & 255) == 0)
      Fmi::check_cancelled();
    auto value = pointvalue[0];
    if (value != kFloatMissing)
    {
      ++valid_count;
      value = xmultiplier * value + xoffset;
    }

    const auto& point = pointvalue.point();

    // Start generating the hash

    CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
    if (!symbolTag(theGlobals, tag_cdt, theState, point, value))
      continue;

    // Animated WebP output: tag the symbol with its time animation frame
    // bucket class so that formatResponse can toggle frame visibility
    if (theState.time_animation_frames && pointvalue.time())
    {
      const int nframes = *theState.time_animation_frames;
      const auto duration = (valid_time_period.end() - valid_time_period.begin()).total_seconds();
      int bucket = 0;
      if (duration > 0 && nframes > 1)
      {
        const auto elapsed = (*pointvalue.time() - valid_time_period.begin()).total_seconds();
        bucket = std::clamp(
            static_cast<int>(static_cast<long>(nframes) * elapsed / duration), 0, nframes - 1);
      }
      std::string cls = "flashanim flashanim-f" + Fmi::to_string(bucket);
      if (tag_cdt["attributes"].Exists("class"))
        cls = tag_cdt["attributes"]["class"].GetString() + " " + cls;
      tag_cdt["attributes"]["class"] = cls;
    }

    group_cdt["tags"].PushBack(tag_cdt);
  }
  return valid_count;
}

#ifndef WITHOUT_OBSERVATION
// ----------------------------------------------------------------------
/*!
 * \brief Read the observations
 */
// ----------------------------------------------------------------------

std::vector<PointData> SymbolLayer::readObservations(const State& theState,
                                                     const Fmi::SpatialReference& crs,
                                                     const Fmi::Box& box,
                                                     const Fmi::DateTime& valid_time,
                                                     const Fmi::TimePeriod& valid_time_period)
{
  PointValues pointvalues;
  // Conditional priorities need extra parameters after the actual one
  auto extra_parameters = point_value_options.extraParameters();
  if (!sources.empty())
  {
    pointvalues = ObservationReader::read(theState,
                                          sources,
                                          extra_parameters,
                                          *this,
                                          *positions,
                                          maxdistance_km,
                                          crs,
                                          box,
                                          valid_time,
                                          valid_time_period);
  }
  else
  {
    auto parameters = extra_parameters;
    parameters.insert(parameters.begin(), paraminfo.parameter);
    pointvalues = ObservationReader::read(theState,
                                          parameters,
                                          *this,
                                          *positions,
                                          maxdistance_km,
                                          crs,
                                          box,
                                          valid_time,
                                          valid_time_period);
  }
  return pointvalues;
}
#endif

// ----------------------------------------------------------------------
/*!
 * \brief Select the first level or the requested level of the data
 */
// ----------------------------------------------------------------------

void SymbolLayer::selectLevel(const Engine::Querydata::Q& q) const
{
  if (q && !q->firstLevel())
    throw Fmi::Exception(BCP, "Unable to set first level in querydata.");

  if (paraminfo.level)
  {
    if (!q)
      throw Fmi::Exception(BCP, "Cannot generate isobands without gridded level data");

    if (!q->selectLevel(*paraminfo.level))
      throw Fmi::Exception(
          BCP, "Level value " + Fmi::to_string(*paraminfo.level) + " is not available!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the grid-engine parameter to the query
 */
// ----------------------------------------------------------------------

void SymbolLayer::addGridParameter(const Engine::Grid::Engine& gridEngine,
                                   const std::string& producerName,
                                   T::AttributeList& attributeList,
                                   QueryServer::Query& query)
{
  std::string pName;

  if (!paraminfo.parameter.empty())
    pName = paraminfo.parameter;
  else
    pName = *projection.projectionParameter;

  auto pos = pName.find(".raw");
  if (pos != std::string::npos)
  {
    attributeList.addAttribute("grid.areaInterpolationMethod",
                               Fmi::to_string(T::AreaInterpolationMethod::Nearest));
    pName.erase(pos, 4);
  }

  std::string param = gridEngine.getParameterString(producerName, pName);
  attributeList.addAttribute("param", param);

  if (!projection.projectionParameter)
    projection.projectionParameter = param;

  if (param == pName && query.mProducerNameList.empty())
  {
    gridEngine.getProducerNameList(producerName, query.mProducerNameList);
    if (query.mProducerNameList.empty())
      query.mProducerNameList.push_back(producerName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void SymbolLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    if (!theState.isObservation(paraminfo.producer))
    {
      if (!sources.empty())
        throw Fmi::Exception(BCP, "Parameter lists are supported only for observations");
      if (!point_value_options.conditional_priorities.empty())
        throw Fmi::Exception(BCP, "Conditional priorities are supported only for observations");
    }

    if (paraminfo.source == std::string("grid"))
      generate_gridEngine(theGlobals, theLayersCdt, theState);
    else
      generate_qEngine(theGlobals, theLayersCdt, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

void SymbolLayer::generate_gridEngine(CTPP::CDT& theGlobals,
                                      CTPP::CDT& theLayersCdt,
                                      State& theState)
{
  try
  {
    const auto* gridEngine = theState.getGridEngine();
    if (!gridEngine || !gridEngine->isEnabled())
      throw Fmi::Exception(BCP, "The grid-engine is disabled!");

    // Time execution
    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
    {
      std::string report = "SymbolLayer::generate finished in %t sec CPU, %w sec real\n";
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
    }

    // A symbol must be defined either globally or for values

    if (!symbol && symbols.empty())
      throw Fmi::Exception(
          BCP,
          "Must define default symbol with 'symbol' or several 'symbols' for specific values in a "
          "symbol-layer");

    if (*projection.crs == "data" && paraminfo.parameter.empty())
      return;

    // Establish the data

    // bool is_legend = theGlobals.Exists("legend");

    // Make sure position generation is initialized

    if (!positions)
      positions = Positions{};

    // Add layer margins to position generation
    positions->addMargins(xmargin, ymargin);

    // Establish the parameter

    if (!symbols.empty() && paraminfo.parameter.empty())
      throw Fmi::Exception(BCP, "Parameter not set for symbol-layer");

    std::shared_ptr<QueryServer::Query> originalGridQuery(new QueryServer::Query());
    QueryServer::QueryConfigurator queryConfigurator;
    T::AttributeList attributeList;

    std::string producerName = gridEngine->getProducerName(*paraminfo.producer);

    auto valid_time = getValidTime();

    // Do this conversion just once for speed:
    NFmiMetTime met_time = valid_time;

    std::string wkt = *projection.crs;
    // std::cout << wkt << "\n";

    if (wkt != "data")
    {
      // Getting WKT and the bounding box of the requested projection.

      if (strstr(wkt.c_str(), "+proj") != wkt.c_str())
        wkt = projection.getCRS().WKT();

      // std::cout << wkt << "\n";

      // Adding the bounding box information into the query.

      add_latlon_bbox_attributes(*originalGridQuery, projection);

      positions->init(paraminfo.producer, projection, valid_time, theState, true);
    }

    // Otherwise the requested projection is the same as the projection of the requested data.
    // This means that we we do not know the actual projection yet and we have to wait that the
    // grid-engine delivers us the requested data and the projection information of the current
    // data.

    // Adding parameter information into the query.

    // A plain symbol at each position needs no data, as with querydata. The data projection
    // cannot be resolved without a parameter though.
    const bool needs_data = (!paraminfo.parameter.empty() || projection.projectionParameter);
    if (!needs_data && wkt == "data")
      return;

    std::shared_ptr<QueryServer::Query> query = originalGridQuery;
    if (needs_data)
    {
      addGridParameter(*gridEngine, producerName, attributeList, *originalGridQuery);

      validateGridOrigintime(theState);
      add_time_attributes(attributeList, getValidTime(), origintime);

      // Transforming information from the attribute list into the query object.
      queryConfigurator.configure(*originalGridQuery, attributeList);

      // Fulfilling information into the query object.

      set_query_locations(*originalGridQuery, positions, projection, paraminfo, theState);

      originalGridQuery->mSearchType = QueryServer::Query::SearchType::TimeSteps;
      originalGridQuery->mAttributeList.addAttribute("grid.crs", wkt);

      add_grid_size_attributes(*originalGridQuery, projection);

      if (wkt == "data")
        add_data_bbox_attribute(*originalGridQuery, projection);

      // The Query object before the query execution.
      // originalGridQuery->print(std::cout,0,0);

      // Executing the query.
      query = gridEngine->executeQuery(originalGridQuery);

      // The Query object after the query execution.
      // query->print(std::cout,0,0);

      // Extracting the projection information from the query result.

      update_projection_size(projection, *query);

      if (!projection.xsize && !projection.ysize)
        throw Fmi::Exception(BCP, "The projection size is unknown!");

      update_data_projection(projection, *query);
    }

    auto crs = projection.getCRS();
    const auto& box = projection.getBox();

    if (wkt == "data")
      return;

    // Initialize inside/outside shapes and intersection isobands

    positions->init(paraminfo.producer, projection, valid_time, theState, true);

    // Update the globals

    addCss(theGlobals, theState);

    // Set the proper symbol on if it is needed
    if (!symbols.empty() && paraminfo.parameter.empty())
      throw Fmi::Exception(
          BCP, "Parameter not set for SymbolLayer even though multiple symbols are in use");

    // Establish the numbers to draw.

    PointValues pointvalues;
    pointvalues = read_gridForecasts(*this, gridEngine, *query, crs, box, valid_time, theState);

    pointvalues = prioritize(pointvalues, point_value_options);

    // Clip if necessary

    addClipRect(theLayersCdt, theGlobals, box, theState);

    // Begin a G-group, put arrows into it as tags

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";

    // Data conversion settings

    double xmultiplier = (multiplier ? *multiplier : 1.0);
    double xoffset = (offset ? *offset : 0.0);

    // Add layer attributes to the group, not to the symbols

    theState.addAttributes(theGlobals, group_cdt, attributes);

    int valid_count =
        addGridSymbols(theGlobals, group_cdt, theState, pointvalues, xmultiplier, xoffset);

    if (valid_count < minvalues)
      throw Fmi::Exception(BCP, "Too few valid values in symbol layer")
          .addParameter("valid values", Fmi::to_string(valid_count))
          .addParameter("minimum count", Fmi::to_string(minvalues));

    // We created only this one layer
    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void SymbolLayer::generate_qEngine(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    // Time execution
    std::string report = "SymbolLayer::generate finished in %t sec CPU, %w sec real\n";
    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);

    // A symbol must be defined either globally or for values

    if (!symbol && symbols.empty())
      throw Fmi::Exception(
          BCP,
          "Must define default symbol with 'symbol' or several 'symbols' for specific values in a "
          "symbol-layer");

    // Establish the data

    bool is_legend = theGlobals.Exists("legend");
    bool use_observations = theState.isObservation(paraminfo.producer) && !is_legend;
    auto q = getModel(theState);

    // Make sure position generation is initialized

    if (!positions)
    {
      positions = Positions{};
      if (use_observations)
        positions->layout = Positions::Layout::Data;
    }

    // Add layer margins to position generation
    positions->addMargins(xmargin, ymargin);

    // Establish the valid time

    const auto now = Fmi::SecondClock::local_time();
    const auto valid_time = (!is_legend ? getValidTime() : now);
    const auto valid_time_period = (!is_legend ? getValidTimePeriod() : Fmi::TimePeriod(now, now));

    // Establish the level

    selectLevel(q);

    // Get projection details

    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // Set the proper symbol on if it is needed
    if (!symbols.empty() && paraminfo.parameter.empty())
      throw Fmi::Exception(
          BCP, "Parameter not set for SymbolLayer even though multiple symbols are in use");

    // Update the globals

    addCss(theGlobals, theState);

    // Initialize inside/outside shapes and intersection isobands

    positions->init(paraminfo.producer, projection, valid_time, theState);

    // Establish the numbers to draw. At this point we know that if
    // use_observations is true, obsengine is not disabled.

    PointValues pointvalues;

    if (!use_observations)
      pointvalues = read_forecasts(*this, q, crs, box, valid_time, theState);
#ifndef WITHOUT_OBSERVATION
    else
      pointvalues = readObservations(theState, crs, box, valid_time, valid_time_period);
#endif

    pointvalues = prioritize(pointvalues, point_value_options);

    // Clip if necessary

    addClipRect(theLayersCdt, theGlobals, box, theState);

    // Begin a G-group, put arrows into it as tags

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";

    // Data conversion settings

    double xmultiplier = (multiplier ? *multiplier : 1.0);
    double xoffset = (offset ? *offset : 0.0);

    // Add layer attributes to the group, not to the symbols

    theState.addAttributes(theGlobals, group_cdt, attributes);

    int valid_count = addSymbols(
        theGlobals, group_cdt, theState, pointvalues, xmultiplier, xoffset, valid_time_period);

    if (valid_count < minvalues)
      throw Fmi::Exception(BCP, "Too few valid values in symbol layer")
          .addParameter("valid values", Fmi::to_string(valid_count))
          .addParameter("minimum count", Fmi::to_string(minvalues));

    // We created only this one layer
    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract information on used parameters
 */
// ----------------------------------------------------------------------

void SymbolLayer::addGridParameterInfo(ParameterInfos& infos, const State& theState) const
{
  if (theState.isObservation(paraminfo.producer))
    return;
  if (!paraminfo.parameter.empty())
  {
    ParameterInfo info(paraminfo.parameter);
    info.producer = paraminfo.producer;
    info.level = paraminfo.level;
    add(infos, info);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void SymbolLayer::getFeatureInfo(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    // Sanity checks
    if (!validLayer(theState))
      return;
    if (paraminfo.parameter.empty())
      return;
    Layer::getFeatureValue(theInfo, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "GetFeatureInfo operation failed!")
        .addParameter("qid", qid)
        .addParameter("Producer", *paraminfo.producer)
        .addParameter("Parameter", paraminfo.parameter);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate MVT layer with point features (qEngine path only).
 */
// ----------------------------------------------------------------------

void SymbolLayer::addMVTLayer(MVTTileBuilder& theBuilder, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;
    if (paraminfo.parameter.empty() && symbols.empty())
      return;

    // Skip observations — no qEngine model available for them
    if (theState.isObservation(paraminfo.producer))
      return;

    // gridEngine path not yet supported for MVT; fall back to qEngine data
    if (paraminfo.source == std::string("grid"))
      return;

    auto q = getModel(theState);
    if (!q)
      return;

    if (!positions)
      positions = Positions{};
    positions->addMargins(xmargin, ymargin);

    selectLevel(q);
    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    const auto valid_time = getValidTime();
    positions->init(paraminfo.producer, projection, valid_time, theState);

    auto pointvalues = read_forecasts(*this, q, crs, box, valid_time, theState);
    pointvalues = prioritize(pointvalues, point_value_options);

    if (pointvalues.empty())
      return;

    Fmi::CoordinateTransformation xform("WGS84", crs);

    const std::string layerName = qid.empty() ? paraminfo.parameter : qid;
    auto& mvtLayer = theBuilder.layer(layerName);

    const double xmultiplier = (multiplier ? *multiplier : 1.0);
    const double xoffset = (offset ? *offset : 0.0);

    for (const auto& pointvalue : pointvalues)
    {
      auto value = pointvalue[0];
      if (value == kFloatMissing)
        continue;

      value = xmultiplier * value + xoffset;

      double x = pointvalue.point().latlon.X();
      double y = pointvalue.point().latlon.Y();
      if (!xform.transform(x, y))
        continue;

      OGRPoint pt(x, y);

      std::vector<std::pair<std::string, MVTValue>> attrs;
      attrs.emplace_back("parameter", paraminfo.parameter);
      attrs.emplace_back("value", value);

      if (!symbols.empty())
      {
        auto selection = Select::attribute(symbols, value);
        if (selection && selection->symbol)
          attrs.emplace_back("symbol", *selection->symbol);
      }
      else if (symbol)
      {
        attrs.emplace_back("symbol", *symbol);
      }

      mvtLayer.addFeature(pt, attrs);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "SymbolLayer::addMVTLayer failed!");
  }
}

#ifndef WITHOUT_OBSERVATION
// ----------------------------------------------------------------------
/*!
 * \brief Fingerprint of the flash data drawn by the layer
 *
 * Also shortens the expiration time of frames whose flash window may still
 * receive strokes. Returns nullopt if no fingerprint is available, in which
 * case the layer must not be cached.
 */
// ----------------------------------------------------------------------

std::optional<std::uint64_t> SymbolLayer::flashGeneration(const State& theState) const
{
  try
  {
    const auto period = getValidTimePeriod();

    // The same area read_flash_observations reads the strokes from
    const auto bbox = getClipBoundingBox(projection.getBox(), projection.getCRS());
    if (bbox.empty())
      return std::nullopt;

    auto generation = theState.getFlashGeneration(period, bbox);
    if (!generation)
      return generation;

    const auto& config = theState.getConfig();
    const auto now = Fmi::SecondClock::universal_time();
    if (period.end() + Fmi::Seconds(config.flashDataLatencySeconds()) > now)
      theState.updateExpirationTime(now + Fmi::Seconds(config.flashExpirationSeconds()));

    return generation;
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    // For example the image size is to be taken from the data, so the area is not
    // known before the data has been read. Not cacheable then, as before.
    return std::nullopt;
  }
}
#endif

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the layer
 */
// ----------------------------------------------------------------------

std::size_t SymbolLayer::hash_value(const State& theState) const
{
  try
  {
    std::optional<std::uint64_t> flash_generation;
    std::size_t observation_fingerprint = 0;

    // A layer without a time is the sample of a legend, which reads no observations.
    // Drawing any other layer without a time fails.
    if (hasValidTime() && theState.isObservation(paraminfo.producer))
    {
#ifndef WITHOUT_OBSERVATION
      // The flash data fingerprint changes exactly when strokes are added to the time
      // window and the area of the image, so also the newest frames can be cached.
      if (*paraminfo.producer == "flash")
        flash_generation = flashGeneration(theState);

      // Other observations: the latest data update time of the producer while late reports
      // may still arrive. Without one the layer is not cached, the observations may be
      // incomplete (late reports, a cache still filling, a database outage).
      if (!flash_generation)
      {
        auto fingerprint =
            theState.getObservationFingerprint(*paraminfo.producer, getValidTimePeriod());
        if (!fingerprint)
          return Fmi::bad_hash;
        observation_fingerprint = *fingerprint;
      }
#else
      if (theState.isOpenObservationWindow(getValidTimePeriod()))
        return Fmi::bad_hash;
#endif
    }

    // No strokes in the time window and area: the layer draws nothing, so the product must
    // get the same hash as without the layer, which keeps the cached images of the layers
    // below it valid, for example radar images during the non-lightning season.
    if (flash_generation && *flash_generation == 0)
      return empty_hash;

    auto hash = Layer::hash_value(theState);

    if (flash_generation)
      Fmi::hash_combine(hash, Fmi::hash_value(*flash_generation));
    if (observation_fingerprint != 0)
      Fmi::hash_combine(hash, Fmi::hash_value(observation_fingerprint));

    if (!(paraminfo.source == std::string("grid")))
    {
      auto model_hash = getModelHashValue(theState);
      if (model_hash)
        Fmi::hash_combine(hash, *model_hash);
    }

    Fmi::hash_combine(hash, countParameterHash(theState, paraminfo.parameter));
    Fmi::hash_combine(hash, Dali::hash_value(positions, theState));
    Fmi::hash_combine(hash, Dali::hash_symbol(symbol, theState));
    Fmi::hash_combine(hash, Fmi::hash_value(scale));
    Fmi::hash_combine(hash, Fmi::hash_value(dx));
    Fmi::hash_combine(hash, Fmi::hash_value(dy));
    Fmi::hash_combine(hash, Dali::hash_value(symbols, theState));
    Fmi::hash_combine(hash, Fmi::hash_value(minvalues));
    Fmi::hash_combine(hash, point_value_options.hash_value());
    Fmi::hash_combine(hash, sources.hash_value());
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string SymbolLayer::generateGeoTiff(State& theState)
{
  try
  {
    return gridDataGeoTiff(*this, paraminfo.parameter, "linear", theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "SymbolLayer::generateGeoTiff failed!");
  }
}

std::string SymbolLayer::generateDataTile(State& theState)
{
  try
  {
    return gridDataTile(*this, paraminfo.parameter, "linear", theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "SymbolLayer::generateDataTile failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
