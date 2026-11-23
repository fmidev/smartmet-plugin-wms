#include "press/CellEval.h"
#include "Config.h"
#include "Hash.h"
#include "Iri.h"
#include "Layer.h"
#include "Select.h"
#include "State.h"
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
  ctx.product_zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(page->tz);
  ctx.product_day = Fmi::DateTime(productDay(theLayer.getValidTime(), *page));

  if (!theCells.empty())
  {
    const auto& q = theModel;
    if (!q)
      throw Fmi::Exception(BCP, theLayerName + ": no querydata for the producer")
          .addParameter("producer",
                        theLayer.paraminfo.producer ? *theLayer.paraminfo.producer : "");
    if (!q->firstLevel())
      throw Fmi::Exception(BCP, theLayerName + ": unable to set the first level in querydata");
    ctx.info = q->info();

    for (const auto& cell : theCells)
    {
      NumberFormat f;
      f.init(cell.format_json, page);
      if (cell.missing_text)
        f.missing = *cell.missing_text;
      ctx.formats.push_back(f);
    }
  }
  return ctx;
}

// ----------------------------------------------------------------------
/*!
 * \brief The value of one cell definition
 *
 * Without an aggregate block the value at the time. With one, the qdpress aggregation over
 * the hour window of the local day of the time, in the same local time as the time.
 */
// ----------------------------------------------------------------------

float cellValue(const Cell& theCell,
                const TableLocation& theLocation,
                const Fmi::DateTime& theTime,
                const CellContext& theContext)
{
  auto& info = *theContext.info;

  if (!info.Param(theCell.param))
    throw Fmi::Exception(BCP, theContext.layer + ": parameter not available in the data")
        .addParameter("parameter", theCell.parameter);

  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);

  if (!theCell.aggregate)
    return aggregateTime(info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {})
        .value;

  const auto& agg = *theCell.aggregate;
  const auto range = cellWindow(agg, theLocation, theTime, theContext);
  return aggregateTime(info, lonlat, agg.function, range, theTime, agg.rules).value;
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
             float theValue,
             float theDirection)
{
  const auto& cell = theCell;
  const auto& fmt = theFormat;
  const double x = theX + cell.dx;
  const double y = theY + cell.dy;

  if (theValue == kFloatMissing)
  {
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

  // A rotated symbol needs the direction, qdpress draws no arrow without one
  std::optional<float> angle;
  if (cell.rotate)
  {
    const auto a = rotateAngle(theDirection, cell.rotate->offset);
    if (!a)
      return;
    angle = static_cast<float>(*a);
  }

  auto cdt = element("use", css_class);

  // librsvg cannot handle scale + transform, the scale goes into the transform
  double scale = cell.scale.value_or(1.0);
  if (auto rescale = selection->attributes.remove("scale"))
    scale *= Fmi::stod(*rescale);
  theState.addAttributes(theGlobals, cdt, selection->attributes);

  const auto& iri = *selection->symbol;
  const auto IRI = Iri::normalize(iri);
  if (theState.addId(IRI))
    theGlobals["includes"][iri] = theState.getSymbol(iri);

  cdt["attributes"]["xlink:href"] = "#" + IRI;
  cdt["attributes"]["transform"] = symbolTransform(x, y, scale, angle);
  theGroup["tags"].PushBack(cdt);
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
    Fmi::hash_combine(hash, Fmi::hash_value(cell.scale));
    for (const auto& rule : cell.texts)
      Fmi::hash_combine(hash, rule.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(cell.circular));
    Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate.has_value()));
    if (cell.rotate)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate->parameter));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.rotate->offset));
    }
    // Includes the hashes of the symbol files
    Fmi::hash_combine(hash, Dali::hash_value(cell.symbols, theState));
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
