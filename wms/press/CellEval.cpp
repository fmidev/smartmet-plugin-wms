#include "press/CellEval.h"
#include "Config.h"
#include "Hash.h"
#include "Iri.h"
#include "Layer.h"
#include "Select.h"
#include "State.h"
#include "press/ConverterCache.h"
#include "press/CustomerSettings.h"
#include "press/LayerCondition.h"
#include "press/Names.h"
#include "press/Settings.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiFastQueryInfo.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// ----------------------------------------------------------------------
/*!
 * \brief SVG coordinate with at most two decimals
 */
// ----------------------------------------------------------------------

std::string coord(double theValue)
{
  auto s = fmt::format("{:.2f}", theValue);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}

CTPP::CDT element(const std::string& theTag, const std::string& theClass)
{
  CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
  cdt["start"] = "<" + theTag;
  cdt["end"] = "/>";
  cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
  if (!theClass.empty())
    cdt["attributes"]["class"] = Fmi::safexmlescape(theClass);
  return cdt;
}

CTPP::CDT text(double theX, double theY, const std::string& theClass, const std::string& theText)
{
  auto cdt = element("text", theClass);
  cdt["attributes"]["x"] = coord(theX);
  cdt["attributes"]["y"] = coord(theY);
  cdt["end"] = ">" + Fmi::safexmlescape(theText) + "</text>";
  return cdt;
}

std::size_t CellAggregate::hash_value() const
{
  auto hash = Fmi::hash_value(static_cast<int>(function));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.first));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.last));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.relative));
  Fmi::hash_combine(hash, Fmi::hash_value(years.has_value()));
  if (years)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(years->first));
    Fmi::hash_combine(hash, Fmi::hash_value(years->second));
  }
  Fmi::hash_combine(hash, Fmi::hash_value(backup_day));
  Fmi::hash_combine(hash, Fmi::hash_value(rules.allow_missing));
  Fmi::hash_combine(hash, Fmi::hash_value(rules.temp_not_mean));
  return hash;
}

namespace
{
// True if the symbol exists (inline in the product or as a file)
bool symbolExists(const State& theState, const std::string& theName)
{
  try
  {
    return !theState.getSymbol(theName).empty();
  }
  catch (...)
  {
    return false;
  }
}

// The night variants of the rule symbols that exist, per rule
std::vector<std::optional<std::string>> nightSymbols(const Cell& theCell,
                                                     const ResolvedMultiRules& theRules,
                                                     const State& theState)
{
  std::vector<std::optional<std::string>> ret(theRules.size());
  if (!theCell.night_suffix)
    return ret;
  std::map<std::string, bool> exists;  // rules share symbols
  for (std::size_t i = 0; i < theRules.size(); i++)
  {
    if (!theRules[i].symbol)
      continue;
    const auto night = *theRules[i].symbol + *theCell.night_suffix;
    auto it = exists.find(night);
    if (it == exists.end())
      it = exists.insert({night, symbolExists(theState, night)}).first;
    if (it->second)
      ret[i] = night;
  }
  return ret;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief The per request evaluation context of a layer
 */
// ----------------------------------------------------------------------

CellContext makeCellContext(const Layer& theLayer,
                            State& theState,
                            const Engine::Querydata::Q& theModel,
                            const std::string& theLayerName,
                            const std::optional<LocalTimeMode>& theLocalTime,
                            const std::vector<TableLocation>& theLocations,
                            const std::vector<Cell>& theCells)
{
  static const Settings default_settings;
  const auto* page = theState.pressSettings();
  if (!page)
    page = &default_settings;

  CellContext ctx;
  ctx.layer = theLayerName;
  ctx.default_language = theState.getConfig().defaultLanguage();
  ctx.language = theLayer.language ? *theLayer.language : ctx.default_language;
  ctx.names = nameOverrides(theState);
  if (theLocalTime)
    ctx.localtime = *theLocalTime;
  else
    ctx.localtime =
        (page->compat == Compat::Qdpress ? LocalTimeMode::Legacy : LocalTimeMode::Product);
  if (ctx.localtime == LocalTimeMode::Station)
    for (const auto& loc : theLocations)
      if (!loc.tz)
        throw Fmi::Exception(BCP, theLayerName + ": location has no time zone")
            .addParameter("location", loc.name);
  ctx.product_tz = page->tz;
  ctx.time_tz = page->tz;
  ctx.product_zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(page->tz);
  ctx.product_day = Fmi::DateTime(productDay(theLayer.getValidTime(), *page));

  // Name and time cells need no data
  if (cellsNeedData(theCells))
  {
    const auto& q = theModel;
    if (!q)
      throw Fmi::Exception(BCP, theLayerName + ": no querydata for the producer")
          .addParameter("producer",
                        theLayer.paraminfo.producer ? *theLayer.paraminfo.producer : "");
    if (!q->firstLevel())
      throw Fmi::Exception(BCP, theLayerName + ": unable to set the first level in querydata");
    ctx.info = q->info();
  }

  for (const auto& cell : theCells)
  {
    NumberFormat f;
    f.init(cell.format_json, page, ctx.language);
    if (cell.missing_text)
      f.missing = *cell.missing_text;
    ctx.formats.push_back(f);
    MultiCell multi;
    if (cell.type == "multisymbol")
    {
      multi.rules = cellMultiRules(cell, theState, theLayerName);
      multi.night = nightSymbols(cell, multi.rules, theState);
    }
    ctx.multi.push_back(std::move(multi));
  }
  return ctx;
}

// ----------------------------------------------------------------------
/*!
 * \brief True if some cell reads querydata
 */
// ----------------------------------------------------------------------

bool cellsNeedData(const std::vector<Cell>& theCells)
{
  for (const auto& cell : theCells)
    if (cell.type != "name" && cell.type != "time" && cell.type != "constant")
      return true;
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief The data of a cell at a location and time
 */
// ----------------------------------------------------------------------

CellData cellData(const Cell& theCell,
                  std::size_t theIndex,
                  const TableLocation& theLocation,
                  const Fmi::DateTime& theTime,
                  const CellContext& theContext)
{
  CellData data;
  if (theCell.type == "name")
  {
    data.name = theLocation.displayName(theContext.language);
    if (theCell.name_time)
      data.name += timeCellText(theTime + Fmi::Hours(theCell.name_time_shift),
                                theCell.tz ? *theCell.tz : theContext.time_tz,
                                theCell.time_format,
                                TimeLocale(theCell.language ? *theCell.language
                                                            : theContext.language,
                                           theContext.names),
                                theLocation,
                                theContext.product_day);
    return data;
  }
  if (theCell.type == "constant")
  {
    data.name = ruleText(theCell.texts.front(), theContext.language, theContext.default_language);
    return data;
  }
  if (theCell.type == "time")
  {
    data.time = timeCellText(theTime,
                             theCell.tz ? *theCell.tz : theContext.time_tz,
                             theCell.time_format,
                             TimeLocale(theCell.language ? *theCell.language : theContext.language,
                                        theContext.names),
                             theLocation,
                             theContext.product_day);
    return data;
  }
  data.value = cellValue(theCell, theLocation, theTime, theContext);
  data.direction = cellDirection(theCell, theLocation, theTime, theContext);
  if (theCell.type == "multisymbol")
    data.symbol = multiSymbol(theCell,
                              theContext.multi.at(theIndex),
                              cellValues(theCell, theLocation, theTime, theContext),
                              theLocation,
                              theTime);
  return data;
}

// ----------------------------------------------------------------------
/*!
 * \brief The symbol of a multisymbol cell
 *
 * qdpress NFmiSymbolParamRect: the matched symbol gets the "_night" suffix when the sun
 * elevation at the location and time is below -0.83 degrees; without a match the Missing symbol
 * is drawn if a missing value was met.
 */
// ----------------------------------------------------------------------

std::optional<std::string> multiSymbol(const Cell& theCell,
                                       const MultiCell& theMulti,
                                       const std::vector<float>& theValues,
                                       const TableLocation& theLocation,
                                       const Fmi::DateTime& theTime)
{
  bool missing_found = false;
  const auto index = matchMulti(theMulti.rules, theValues, &missing_found);
  if (!index)
  {
    if (missing_found)
      return theCell.missing_symbol;
    return {};
  }

  const auto& symbol = theMulti.rules[*index].symbol;
  if (!symbol || *index >= theMulti.night.size() || !theMulti.night[*index])
    return symbol;

  if (solarElevation(theLocation.longitude, theLocation.latitude, theTime) < night_elevation)
    return theMulti.night[*index];
  return symbol;
}

// ----------------------------------------------------------------------
/*!
 * \brief The rules of a multisymbol cell with the variables resolved
 */
// ----------------------------------------------------------------------

ResolvedMultiRules cellMultiRules(const Cell& theCell,
                                  const State& theState,
                                  const std::string& theLayerName,
                                  std::size_t* theHash)
{
  const auto& settings = customerSettings(theState);
  const VariableLookup lookup = [&settings](const std::string& theName)
  { return settings.variable(theName); };

  // The hash resolves the same rules, the render warns about inverted ranges
  const bool warn = (theHash == nullptr);
  if (theCell.table.empty())
    return resolveMultiRules(theCell.rules, lookup, theLayerName + ": multisymbol cell", warn);

  const auto root =
      customerRoot(theState.getConfig().rootDirectory(theState.useWms()), theState.getCustomer());
  const auto path = resolveCustomerPath(root, multiTablePath(theCell.table));
  const auto table = loadMultiTable(path, theCell.parameters);
  if (theHash)
  {
    Fmi::hash_combine(*theHash, Fmi::hash_value(table->path));
    Fmi::hash_combine(*theHash, Fmi::hash_value(table->mtime));
    Fmi::hash_combine(*theHash, Fmi::hash_value(table->size));
  }
  return resolveMultiRules(
      table->rules, lookup, theLayerName + ": multisymbol table '" + theCell.table + "'", warn);
}

// ----------------------------------------------------------------------
/*!
 * \brief The value of one cell definition
 *
 * Without an aggregate block the value at the time. With one, the qdpress aggregation over
 * the hour window of the local day of the time, in the same local time as the time.
 */
// ----------------------------------------------------------------------

// qdpress ValueFactor: applied after the reading and aggregation, only to a non-missing value
static float applyFactor(const Cell& theCell, float theValue)
{
  if (theValue == kFloatMissing || theCell.factor == 1)
    return theValue;
  return static_cast<float>(theValue * theCell.factor);
}

float cellValue(const Cell& theCell,
                const TableLocation& theLocation,
                const Fmi::DateTime& theTime,
                const CellContext& theContext)
{
  // A multisymbol cell has no single value (see cellValues), a name or time cell no value at all
  if (theCell.type == "multisymbol" || theCell.type == "name" || theCell.type == "time" ||
      theCell.type == "constant")
    return kFloatMissing;

  auto& info = *theContext.info;

  if (!info.Param(theCell.param))
  {
    // qdpress computes the sun elevation (momentary, no aggregation) instead of reading it
    if (theCell.param == kFmiSolarElevation)
      return applyFactor(theCell,
                         solarElevation(theLocation.longitude, theLocation.latitude, theTime));
    throw Fmi::Exception(BCP, theContext.layer + ": parameter not available in the data")
        .addParameter("parameter", theCell.parameter);
  }

  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);

  float value = kFloatMissing;
  if (!theCell.aggregate)
    value = aggregateTime(info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {})
                .value;
  else
  {
    const auto& agg = *theCell.aggregate;
    const auto range = cellWindow(agg, theLocation, theTime, theContext);
    value = aggregateTime(info, lonlat, agg.function, range, theTime, agg.rules).value;
  }
  return applyFactor(theCell, value);
}

// ----------------------------------------------------------------------
/*!
 * \brief The momentary parameter values of a multisymbol cell
 *
 * qdpress (NFmiParamRect::ReadCurrentValue of MultiParams) replaces a missing FogIntensity or
 * ProbabilityThunderstorm by 0 so that a missing minor parameter does not hide the symbol.
 */
// ----------------------------------------------------------------------

std::vector<float> cellValues(const Cell& theCell,
                              const TableLocation& theLocation,
                              const Fmi::DateTime& theTime,
                              const CellContext& theContext)
{
  std::vector<float> values;
  if (theCell.type != "multisymbol")
    return values;

  auto& info = *theContext.info;
  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);
  for (std::size_t i = 0; i < theCell.params.size(); i++)
  {
    const auto param = theCell.params[i];
    if (!info.Param(param))
    {
      if (param == kFmiSolarElevation)
      {
        values.push_back(applyFactor(
            theCell, solarElevation(theLocation.longitude, theLocation.latitude, theTime)));
        continue;
      }
      throw Fmi::Exception(BCP, theContext.layer + ": parameter not available in the data")
          .addParameter("parameter", theCell.parameters[i]);
    }
    float value = kFloatMissing;
    if (i < theCell.aggregates.size() && theCell.aggregates[i])
    {
      // qdpress integrates every parameter of the multisymbol over the period of the cell
      const auto& agg = *theCell.aggregates[i];
      const auto range = cellWindow(agg, theLocation, theTime, theContext);
      value = aggregateTime(info, lonlat, agg.function, range, theTime, agg.rules).value;
    }
    else
      value = aggregateTime(
                  info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {})
                  .value;
    value = applyFactor(theCell, value);
    if (value == kFloatMissing &&
        (param == kFmiFogIntensity || param == kFmiProbabilityThunderstorm))
      value = 0;
    values.push_back(value);
  }
  return values;
}

// ----------------------------------------------------------------------
/*!
 * \brief The momentary direction of a rotated symbol cell
 */
// ----------------------------------------------------------------------

float cellDirection(const Cell& theCell,
                    const TableLocation& theLocation,
                    const Fmi::DateTime& theTime,
                    const CellContext& theContext)
{
  if (!theCell.rotate)
    return kFloatMissing;

  auto& info = *theContext.info;
  if (!info.Param(theCell.rotate->param))
    throw Fmi::Exception(BCP, theContext.layer + ": rotate parameter not available in the data")
        .addParameter("parameter", theCell.rotate->parameter);

  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);
  return aggregateTime(info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {})
      .value;
}

// ----------------------------------------------------------------------
/*!
 * \brief The aggregation window of the local day of the time
 */
// ----------------------------------------------------------------------

TimeRange cellWindow(const CellAggregate& theAggregate,
                     const TableLocation& theLocation,
                     const Fmi::DateTime& theTime,
                     const CellContext& theContext)
{
  const auto& agg = theAggregate;

  WindowContext ctx;
  ctx.first_plot_time = theTime;
  ctx.segment_time = theTime;
  ctx.longitude = theLocation.longitude;
  switch (theContext.localtime)
  {
    case LocalTimeMode::Utc:
      ctx.local = false;
      break;
    case LocalTimeMode::Product:
      ctx.tz = theContext.product_tz;
      break;
    case LocalTimeMode::Station:
      ctx.tz = theLocation.tz.value_or("UTC");
      break;
    case LocalTimeMode::Legacy:
      ctx.rule = LocalTimeRule::Legacy;
      ctx.legacy_dst =
          Fmi::LocalDateTime(
              theContext.product_day.date(),
              Fmi::Hours(12),
              Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki"))
              .dst_on();
      break;
  }

  return adjustWindow(resolveWindow(agg.hours, ctx), agg.backup_day, agg.years);
}

// ----------------------------------------------------------------------
/*!
 * \brief Add a symbol <use> of a symbol or multisymbol cell
 *
 * A rotated symbol needs the direction, qdpress draws no arrow without one. With theRotate false
 * the rotate block of the cell is ignored.
 */
// ----------------------------------------------------------------------

namespace
{
void addSymbol(CTPP::CDT& theGlobals,
               CTPP::CDT& theGroup,
               State& theState,
               const Cell& theCell,
               const std::string& theClass,
               double theX,
               double theY,
               const std::string& theSymbol,
               Attributes* theAttributes,
               float theDirection,
               bool theRotate = true)
{
  std::optional<float> angle;
  if (theCell.rotate && theRotate)
  {
    const auto a = rotateAngle(theDirection, theCell.rotate->offset);
    if (!a)
      return;
    angle = static_cast<float>(*a);
  }

  auto cdt = element("use", theClass);

  // librsvg cannot handle scale + transform, the scale goes into the transform
  double scale = theCell.scale.value_or(1.0);
  if (theAttributes)
  {
    if (auto rescale = theAttributes->remove("scale"))
      scale *= Fmi::stod(*rescale);
    theState.addAttributes(theGlobals, cdt, *theAttributes);
  }

  const auto& iri = theSymbol;
  const auto IRI = Iri::normalize(iri);
  if (theState.addId(IRI))
    theGlobals["includes"][iri] = theState.getSymbol(iri);

  cdt["attributes"]["xlink:href"] = "#" + IRI;
  cdt["attributes"]["transform"] = symbolTransform(theX, theY, scale, angle);
  theGroup["tags"].PushBack(cdt);
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Add the text or symbol of one cell definition
 */
// ----------------------------------------------------------------------

void addCell(CTPP::CDT& theGlobals,
             CTPP::CDT& theGroup,
             State& theState,
             const Cell& theCell,
             const NumberFormat& theFormat,
             const CellContext& theContext,
             double theX,
             double theY,
             const CellData& theData)
{
  const auto& cell = theCell;
  const auto& fmt = theFormat;
  const double x = theX + cell.dx;
  const double y = theY + cell.dy;
  const auto theValue = theData.value;
  const auto theDirection = theData.direction;

  if (cell.type == "name" || cell.type == "constant")
  {
    theGroup["tags"].PushBack(text(x, y, cell.css_class, theData.name));
    return;
  }

  if (cell.type == "time")
  {
    theGroup["tags"].PushBack(text(x, y, cell.css_class, theData.time));
    return;
  }

  if (cell.type == "multisymbol")
  {
    // As qdpress: no matching rule (or a rule without a symbol) draws nothing
    if (!theData.symbol)
      return;
    addSymbol(theGlobals,
              theGroup,
              theState,
              cell,
              cell.css_class,
              x,
              y,
              *theData.symbol,
              nullptr,
              theDirection);
    return;
  }

  if (theValue == kFloatMissing)
  {
    // A symbol cell may draw a symbol instead of the missing text, never rotated
    if (cell.type == "symbol" && cell.missing_symbol)
    {
      addSymbol(theGlobals,
                theGroup,
                theState,
                cell,
                joinClasses(cell.css_class, cell.missing_class),
                x,
                y,
                *cell.missing_symbol,
                nullptr,
                theDirection,
                false);
      return;
    }
    theGroup["tags"].PushBack(
        text(x, y, joinClasses(cell.css_class, cell.missing_class), format(theValue, fmt)));
    return;
  }

  const auto css_class =
      joinClasses(cell.css_class, cellClass(cell.classes, theValue, printsNegative(theValue, fmt)));

  if (cell.type == "number")
  {
    theGroup["tags"].PushBack(text(x, y, css_class, format(theValue, fmt)));
    return;
  }

  if (cell.type == "text")
  {
    // No matching rule draws nothing
    const auto index = matchText(theValue, cell.texts, cell.circular);
    if (!index)
      return;
    const auto& rule = cell.texts[*index];
    theGroup["tags"].PushBack(
        text(x,
             y,
             joinClasses(css_class, rule.css_class),
             ruleText(rule, theContext.language, theContext.default_language)));
    return;
  }

  // A symbol as in SymbolLayer, no output if no symbol matches the value
  auto selection = Select::attribute(cell.symbols, theValue);
  if (!selection || !selection->symbol)
    return;

  addSymbol(theGlobals,
            theGroup,
            theState,
            cell,
            css_class,
            x,
            y,
            *selection->symbol,
            &selection->attributes,
            theDirection);
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash of the cell definitions
 */
// ----------------------------------------------------------------------

void hash_combine_cells(std::size_t& hash, const std::vector<Cell>& theCells, const State& theState)
{
  for (const auto& cell : theCells)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(cell.type));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.parameter));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.css_class));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.dx));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.dy));
    Fmi::hash_combine(hash, cell.format.hash_value());
    for (const auto& rule : cell.classes)
      Fmi::hash_combine(hash, rule.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_text));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_class));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.aggregate.has_value()));
    if (cell.aggregate)
      Fmi::hash_combine(hash, cell.aggregate->hash_value());
    // Set only with "factor", other hashes stay the same
    if (cell.factor != 1)
      Fmi::hash_combine(hash, Fmi::hash_value(cell.factor));
    // Set only with "isoline_label", other hashes stay the same
    if (cell.isoline_label)
      Fmi::hash_combine(hash, cell.isoline_label->hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(cell.scale));
    for (const auto& rule : cell.texts)
      Fmi::hash_combine(hash, rule.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(cell.circular));
    // Set in time cells and name cells with a time suffix only, other hashes stay the same
    if (cell.type == "time" || cell.name_time)
    {
      if (cell.name_time_shift != 0)
        Fmi::hash_combine(hash, Fmi::hash_value(cell.name_time_shift));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.time_format));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.language));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.tz));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate.has_value()));
    if (cell.rotate)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate->parameter));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate->offset));
      // Set only with "north": "true", other hashes stay the same
      if (cell.rotate->true_north)
        Fmi::hash_combine(hash, Fmi::hash_value(std::string("true north")));
    }
    // Includes the hashes of the symbol files
    Fmi::hash_combine(hash, Dali::hash_value(cell.symbols, theState));
    // Not set in the symbol cells of earlier versions, whose hash stays the same
    if (cell.type == "symbol" && cell.missing_symbol)
      Fmi::hash_combine(hash, Dali::hash_symbol(*cell.missing_symbol, theState));
    // Empty for all cells without subsets
    for (auto i : cell.active_rows)
      Fmi::hash_combine(hash, Fmi::hash_value(i));
    for (auto i : cell.active_columns)
      Fmi::hash_combine(hash, Fmi::hash_value(-1 - i));

    if (cell.type == "multisymbol")
    {
      for (const auto& p : cell.parameters)
        Fmi::hash_combine(hash, Fmi::hash_value(p));
      // Set only with "aggregate", other hashes stay the same
      for (std::size_t i = 0; i < cell.aggregates.size(); i++)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(i));
        Fmi::hash_combine(hash, Fmi::hash_value(cell.aggregates[i].has_value()));
        if (cell.aggregates[i])
          Fmi::hash_combine(hash, cell.aggregates[i]->hash_value());
      }
      Fmi::hash_combine(hash, Fmi::hash_value(cell.table));
      // The resolved rules include the table contents and the variable values used
      const auto rules = cellMultiRules(cell, theState, "Multisymbol cell", &hash);
      std::set<std::string> symbols;
      for (const auto& rule : rules)
      {
        Fmi::hash_combine(hash, rule.hash_value());
        if (rule.symbol)
          symbols.insert(*rule.symbol);
      }
      for (const auto& symbol : symbols)
        Fmi::hash_combine(hash, Dali::hash_symbol(symbol, theState));

      // Not set in the cells of earlier versions, whose hash stays the same
      if (cell.missing_symbol)
        Fmi::hash_combine(hash, Dali::hash_symbol(*cell.missing_symbol, theState));
      if (cell.night_suffix)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(*cell.night_suffix));
        // Which night variants exist and their files
        for (const auto& night : nightSymbols(cell, rules, theState))
        {
          Fmi::hash_combine(hash, Fmi::hash_value(night.has_value()));
          if (night)
            Fmi::hash_combine(hash, Dali::hash_symbol(*night, theState));
        }
      }
    }
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
