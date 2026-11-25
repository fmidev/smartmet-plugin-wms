#include "press/ChartLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include "press/ChartObservations.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include "press/TimeFormat.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <timeseries/ParameterFactory.h>
#include <algorithm>
#include <cmath>
#include <limits>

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
const char* layer_name = "Chart layer";

// The largest day offset of a period end
const int max_days = 366;

// The longest period in days: a year of 12 calendar months with a leap day
const int max_period = 367;

// The largest calendar month shift of a period end
const int max_months = 12;

FmiParameterName parseParameter(const std::string& theName)
{
  return static_cast<FmiParameterName>(TS::ParameterFactory::instance().parse(theName).number());
}

double number(const Json::Value& theJson, const char* theName, double theDefault)
{
  return TableJson::getDouble(theJson, theName, theDefault);
}

int integer(const Json::Value& theJson, const char* theName, int theDefault)
{
  const auto& j = theJson[theName];
  if (j.isNull())
    return theDefault;
  if (!j.isInt())
    throw Fmi::Exception(BCP, std::string("Chart layer: '") + theName + "' must be an integer");
  return j.asInt();
}

std::string string(const Json::Value& theJson, const char* theName, const std::string& theDefault)
{
  if (theJson[theName].isNull())
    return theDefault;
  return TableJson::getString(theJson, theName);
}

const Json::Value& object(const Json::Value& theJson, const std::string& theName)
{
  if (!theJson.isObject())
    throw Fmi::Exception(BCP, "Chart layer: '" + theName + "' must be a JSON object");
  return theJson;
}

ChartPeriodEnd parsePeriodEnd(const Json::Value& theJson, const std::string& theName, bool theTo)
{
  if (theJson.isString())
  {
    if (!theTo && theJson.asString() == "month_start")
      return ChartPeriodEnd{true, 0};
    throw Fmi::Exception(
        BCP, "Chart layer: unknown period." + theName + " '" + theJson.asString() + "'");
  }
  TableJson::checkKeys(
      object(theJson, "period." + theName), {"day", "months", "month_start"}, "period." + theName);
  const int day = integer(theJson, "day", 0);
  if (std::abs(day) > max_days)
    throw Fmi::Exception(BCP, "Chart layer: period." + theName + ".day out of range")
        .addParameter("day", std::to_string(day));
  const int months = integer(theJson, "months", 0);
  if (std::abs(months) > max_months)
    throw Fmi::Exception(BCP, "Chart layer: period." + theName + ".months out of range")
        .addParameter("months", std::to_string(months));
  const auto& month_start = theJson["month_start"];
  if (!month_start.isNull() && !month_start.isBool())
    throw Fmi::Exception(BCP,
                         "Chart layer: 'period." + theName + ".month_start' must be a boolean");
  if (month_start.asBool() && theTo)
    throw Fmi::Exception(BCP, "Chart layer: period.to cannot be a month start");
  return ChartPeriodEnd{month_start.asBool(), day, months};
}

ChartLayer::Series parseSeries(const Json::Value& theJson, bool theObservation)
{
  TableJson::checkKeys(object(theJson, "series"),
                       {"type",
                        "producer",
                        "parameter",
                        "hour",
                        "localtime",
                        "aggregate",
                        "class",
                        "dash",
                        "width",
                        "offset",
                        "min_value"},
                       "series");
  ChartLayer::Series s;
  if (theJson["type"].isNull())
    throw Fmi::Exception(BCP, "Chart layer: chart series needs a 'type'");
  s.type = TableJson::getString(theJson, "type");
  if (s.type != "line" && s.type != "bar" && s.type != "reference")
    throw Fmi::Exception(BCP, "Chart layer: unknown series type '" + s.type + "'");
  if (theJson.isMember("producer"))
    s.producer = TableJson::getString(theJson, "producer");
  s.parameter = TableJson::getString(theJson, "parameter");
  if (s.parameter.empty())
    throw Fmi::Exception(BCP, "Chart layer: series needs a 'parameter'");
  // Observation parameter names are the names of the observation engine, not newbase ones
  if (!theObservation)
    s.param = parseParameter(s.parameter);
  s.hour = integer(theJson, "hour", s.hour);
  if (s.hour < 0 || s.hour > 23)
    throw Fmi::Exception(BCP, "Chart layer: series 'hour' must be in the range 0-23");
  if (theJson.isMember("localtime"))
    s.localtime = TableJson::parseLocalTime(TableJson::getString(theJson, "localtime"));
  s.observation = theObservation;
  if (theJson.isMember("aggregate"))
  {
    auto aggregate = object(theJson["aggregate"], "aggregate");
    if (theObservation)
    {
      // The observations are already daily or monthly values: no hours, years or time shifts
      TableJson::checkKeys(aggregate,
                           {"function", "allow_missing"},
                           "observation series aggregate (the values are already daily)");
      aggregate["hours"] = Json::Value(Json::arrayValue);
      aggregate["hours"].append(0);
      aggregate["hours"].append(23);
    }
    s.aggregate = TableJson::parseAggregate(aggregate);
  }
  s.css_class = string(theJson, "class", s.css_class);
  const auto& dash = theJson["dash"];
  if (!dash.isNull())
  {
    if (!dash.isArray() || dash.empty())
      throw Fmi::Exception(BCP, "Chart layer: 'dash' must be a non-empty array of numbers");
    for (const auto& d : dash)
    {
      if (!d.isNumeric() || d.asDouble() < 0)
        throw Fmi::Exception(BCP, "Chart layer: 'dash' must be a non-empty array of numbers");
      s.dash.push_back(d.asDouble());
    }
  }
  if (s.type == "line" && (theJson.isMember("width") || theJson.isMember("offset")))
    throw Fmi::Exception(BCP, "Chart layer: 'width' and 'offset' are for bar and reference series");
  s.width = number(theJson, "width", s.width);
  if (!(s.width > 0 && s.width <= 1))
    throw Fmi::Exception(BCP, "Chart layer: series 'width' must be in the range (0, 1]");
  s.offset = number(theJson, "offset", s.offset);
  if (!std::isfinite(s.offset) || std::abs(s.offset) > 1)
    throw Fmi::Exception(BCP, "Chart layer: series 'offset' must be in the range [-1, 1]");
  if (theJson.isMember("min_value"))
  {
    const auto& json = theJson["min_value"];
    if (!json.isNumeric() || !std::isfinite(json.asDouble()))
      throw Fmi::Exception(BCP, "Chart layer: series 'min_value' must be a number");
    s.min_value = json.asDouble();
  }
  return s;
}

ChartStep parseStep(const std::string& theStep)
{
  if (theStep == "day")
    return ChartStep::Day;
  if (theStep == "month")
    return ChartStep::Month;
  throw Fmi::Exception(BCP, "Chart layer: unknown period.step '" + theStep + "'");
}

SlotCombine slotCombine(Modifier theFunction)
{
  switch (theFunction)
  {
    case Modifier::Min:
      return SlotCombine::Min;
    case Modifier::Max:
      return SlotCombine::Max;
    case Modifier::Mean:
      return SlotCombine::Mean;
    case Modifier::Sum:
      return SlotCombine::Sum;
    case Modifier::None:
      break;
  }
  throw Fmi::Exception(BCP, "Chart layer: month slots need an aggregate function");
}

// The slot values of an observation series: the daily or monthly observations of the station by
// the UTC date of their time stamps, combined as the daily values of the slots
std::vector<std::optional<double>> observationValues(const ChartLayer::Series& theSeries,
                                                     const std::string& theStationType,
                                                     int theFmisid,
                                                     const std::vector<ChartSlot>& theSlots,
                                                     const Fmi::Date& theProductDay,
                                                     const State& theState)
{
  std::vector<std::optional<double>> ys;
  if (theSlots.empty())
    return ys;

  const Fmi::DateTime start(theProductDay + theSlots.front().start, Fmi::Hours(0));
  const Fmi::DateTime end(theProductDay + theSlots.back().end, Fmi::Hours(0));
  const auto observations =
      readObservationDays(theState, theStationType, theFmisid, theSeries.parameter, start, end);

  const auto combine =
      (theSeries.aggregate ? slotCombine(theSeries.aggregate->function) : SlotCombine::Sum);
  const bool allow_missing = (theSeries.aggregate && theSeries.aggregate->rules.allow_missing);

  for (const auto& slot : theSlots)
  {
    std::vector<std::optional<double>> daily;
    for (int day = slot.start; day < slot.end; day++)
    {
      const auto it = observations.find(theProductDay + day);
      daily.emplace_back(it == observations.end() ? std::nullopt
                                                  : std::optional<double>(it->second));
    }
    ys.push_back(combineSlot(daily, combine, allow_missing, theSeries.min_value));
  }
  return ys;
}

// A line, rect or polyline with the default stroke the CSS of the class can override
CTPP::CDT stroked(const std::string& theTag, const std::string& theClass)
{
  auto cdt = element(theTag, theClass);
  cdt["attributes"]["fill"] = "none";
  cdt["attributes"]["stroke"] = "black";
  return cdt;
}

CTPP::CDT anchoredText(double theX,
                       double theY,
                       const std::string& theClass,
                       const std::string& theText,
                       const char* theAnchor)
{
  auto cdt = text(theX, theY, theClass, theText);
  cdt["attributes"]["text-anchor"] = theAnchor;
  return cdt;
}

void addDash(CTPP::CDT& theCdt, const std::vector<double>& theDash)
{
  if (theDash.empty())
    return;
  std::string dash;
  for (double d : theDash)
    dash += (dash.empty() ? "" : " ") + coord(d);
  theCdt["attributes"]["stroke-dasharray"] = dash;
}

void hash_location(std::size_t& hash, const TableLocation& loc)
{
  Fmi::hash_combine(hash, Fmi::hash_value(loc.name));
  for (const auto& name_value : loc.display)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(name_value.first));
    Fmi::hash_combine(hash, Fmi::hash_value(name_value.second));
  }
  Fmi::hash_combine(hash, Fmi::hash_value(loc.longitude));
  Fmi::hash_combine(hash, Fmi::hash_value(loc.latitude));
  Fmi::hash_combine(hash, Fmi::hash_value(loc.tz));
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void ChartLayer::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "chart");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Chart-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "chart";

    // Geometry
    Json::Value geometry(Json::objectValue);
    for (const char* name : {"x", "y", "width", "height"})
      geometry[name] = JsonTools::remove(theJson, name);
    x = number(geometry, "x", 0);
    y = number(geometry, "y", 0);
    width = number(geometry, "width", 0);
    height = number(geometry, "height", 0);

    auto json = JsonTools::remove(theJson, "margins");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "margins"), {"left", "right", "top", "bottom"}, "margins");
      margin_left = number(json, "left", margin_left);
      margin_right = number(json, "right", margin_right);
      margin_top = number(json, "top", margin_top);
      margin_bottom = number(json, "bottom", margin_bottom);
    }
    if (width - margin_left - margin_right <= 0 || height - margin_top - margin_bottom <= 0)
      throw Fmi::Exception(BCP, "Chart layer: the plot area inside the margins is empty")
          .addParameter("width", Fmi::to_string(width))
          .addParameter("height", Fmi::to_string(height));

    json = JsonTools::remove(theJson, "location");
    if (json.isNull())
      throw Fmi::Exception(BCP, "Chart layer: 'location' is required");
    location = TableJson::parseLocation(object(json, "location"), false, false, true);

    json = JsonTools::remove(theJson, "period");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "period"), {"from", "to", "step"}, "period");
      if (json.isMember("from"))
        from = parsePeriodEnd(json["from"], "from", false);
      if (json.isMember("to"))
        to = parsePeriodEnd(json["to"], "to", true);
      if (!from.month_start && !to.month_start && from.months == to.months && from.day > to.day)
        throw Fmi::Exception(BCP, "Chart layer: period.from is after period.to");
      if (json.isMember("step"))
        step = parseStep(TableJson::getString(json, "step"));
    }

    json = JsonTools::remove(theJson, "series");
    if (!json.isArray() || json.empty())
      throw Fmi::Exception(BCP, "Chart layer: 'series' must be a non-empty array");
    for (const auto& j : json)
    {
      const bool observation = theState.isObservation(seriesProducer(j, theState));
      requireObservationFmisid(observation, location.fmisid);
      series.push_back(parseSeries(j, observation));
    }

    // A month slot combines the daily aggregates of its days
    if (step == ChartStep::Month)
      for (const auto& s : series)
        if (!s.aggregate)
          throw Fmi::Exception(
              BCP, "Chart layer: period.step 'month' needs an aggregate in every series")
              .addParameter("parameter", s.parameter);

    // Station local time needs the time zone of the location
    for (const auto& s : series)
      if (!s.observation && s.localtime == LocalTimeMode::Station && !location.tz)
        location.tz =
            theState.getGeoEngine().getTimeZoneName(location.longitude, location.latitude);

    json = JsonTools::remove(theJson, "x_axis");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "x_axis"), {"format", "every", "class", "dy"}, "x_axis");
      x_axis.format = string(json, "format", x_axis.format);
      x_axis.every = integer(json, "every", x_axis.every);
      if (x_axis.every < 1)
        throw Fmi::Exception(BCP, "Chart layer: 'x_axis.every' must be at least 1");
      x_axis.css_class = string(json, "class", x_axis.css_class);
      x_axis.dy = number(json, "dy", x_axis.dy);
    }

    json = JsonTools::remove(theJson, "y_axis");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "y_axis"),
                           {"max_ticks", "label_every", "format", "class", "dx", "dy"},
                           "y_axis");
      y_axis.max_ticks = integer(json, "max_ticks", y_axis.max_ticks);
      y_axis.label_every = integer(json, "label_every", y_axis.label_every);
      if (y_axis.label_every < 1)
        throw Fmi::Exception(BCP, "Chart layer: 'y_axis.label_every' must be at least 1");
      if (y_axis.max_ticks < 3)
        throw Fmi::Exception(BCP, "Chart layer: 'y_axis.max_ticks' must be at least 3");
      y_axis.format_json = json["format"];
      y_axis.css_class = string(json, "class", y_axis.css_class);
      y_axis.dx = number(json, "dx", y_axis.dx);
      y_axis.dy = number(json, "dy", y_axis.dy);
    }
    y_axis.format.init(y_axis.format_json, nullptr);

    json = JsonTools::remove(theJson, "grid");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "grid"), {"class"}, "grid");
      grid_class = string(json, "class", "grid");
    }

    json = JsonTools::remove(theJson, "frame");
    if (!json.isNull())
    {
      TableJson::checkKeys(object(json, "frame"), {"class"}, "frame");
      frame_class = string(json, "class", frame_class);
    }

    json = JsonTools::remove(theJson, "title");
    if (!json.isNull())
    {
      TableJson::checkKeys(
          object(json, "title"), {"text", "format", "range_format", "class", "dy"}, "title");
      Title t;
      const auto& txt = json["text"];
      if (txt.isString())
        t.text[""] = txt.asString();
      else if (txt.isObject())
      {
        for (const auto& lang : txt.getMemberNames())
          t.text[lang] = TableJson::getString(txt, lang.c_str());
      }
      else if (!txt.isNull())
        throw Fmi::Exception(BCP, "Chart layer: 'title.text' must be a string or an object");
      if (json.isMember("format"))
        t.format = TableJson::getString(json, "format");
      if (txt.isNull() == !t.format.has_value())
        throw Fmi::Exception(BCP, "Chart layer: title needs exactly one of 'text' and 'format'");
      if (json.isMember("range_format"))
      {
        if (!t.format)
          throw Fmi::Exception(BCP, "Chart layer: 'title.range_format' needs 'title.format'");
        t.range_format = TableJson::getString(json, "range_format");
      }
      t.css_class = string(json, "class", t.css_class);
      t.dy = number(json, "dy", t.dy);
      title = t;
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The querydata of a series: its producer, else the layer producer, else the default
 */
// ----------------------------------------------------------------------

std::string ChartLayer::seriesProducer(const Series& theSeries, const State& theState) const
{
  if (theSeries.producer)
    return *theSeries.producer;
  if (paraminfo.producer)
    return *paraminfo.producer;
  return theState.getConfig().defaultModel();
}

std::string ChartLayer::seriesProducer(const Json::Value& theSeriesJson,
                                       const State& theState) const
{
  const auto& producer = theSeriesJson["producer"];
  if (producer.isString())
    return producer.asString();
  if (paraminfo.producer)
    return *paraminfo.producer;
  return theState.getConfig().defaultModel();
}

Engine::Querydata::Q ChartLayer::seriesModel(const Series& theSeries, const State& theState) const
{
  const auto producer = seriesProducer(theSeries, theState);
  if (theState.isObservation(producer))
    throw Fmi::Exception(BCP, "Chart layer: the series producer is not querydata")
        .addParameter("producer", producer);
  if (origintime)
    return theState.getModel(producer, *origintime);
  return theState.getModel(producer);
}

std::size_t ChartLayer::seriesModelHash(const Series& theSeries, const State& theState) const
{
  const auto producer = seriesProducer(theSeries, theState);
  if (theState.isObservation(producer))
    return Engine::Querydata::hash_value(Engine::Querydata::Q());
  if (origintime)
    return theState.getModelHashValue(producer, *origintime);
  return theState.getModelHashValue(producer);
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void ChartLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;

    const std::vector<TableLocation> locations{location};

    // Context without data: language, product day and zone
    const auto base = makeCellContext(*this, theState, {}, layer_name, std::nullopt, locations, {});
    const auto slots = chartSlots(base.product_day.date(), from, to, step);
    if (!slots.empty() && slots.back().end - slots.front().start > max_period)
      throw Fmi::Exception(BCP, "Chart layer: the period is too long")
          .addParameter("days", Fmi::to_string(slots.back().end - slots.front().start));

    // The slot values of every series: the combined daily values of the days of the slot
    std::vector<std::vector<std::optional<double>>> values;
    double vmin = std::numeric_limits<double>::infinity();
    double vmax = -std::numeric_limits<double>::infinity();
    for (const auto& s : series)
    {
      if (s.observation)
      {
        values.push_back(observationValues(s,
                                           seriesProducer(s, theState),
                                           *location.fmisid,
                                           slots,
                                           base.product_day.date(),
                                           theState));
        for (const auto& value : values.back())
          if (value)
          {
            vmin = std::min(vmin, *value);
            vmax = std::max(vmax, *value);
            if (s.type == "bar")
            {
              vmin = std::min(vmin, 0.0);
              vmax = std::max(vmax, 0.0);
            }
          }
        continue;
      }

      auto q = seriesModel(s, theState);
      if (!q)
        throw Fmi::Exception(BCP, "Chart layer: no querydata for the series producer")
            .addParameter("producer", seriesProducer(s, theState));
      if (!q->firstLevel())
        throw Fmi::Exception(BCP, "Chart layer: unable to set the first level in querydata");

      auto ctx = makeCellContext(*this, theState, q, layer_name, s.localtime, locations, {});
      ctx.info = q->info();

      Cell cell;
      cell.type = "number";
      cell.parameter = s.parameter;
      cell.param = s.param;
      cell.aggregate = s.aggregate;

      // Day slots have one day, so the combination is the daily value itself
      const auto combine = (s.aggregate ? slotCombine(s.aggregate->function) : SlotCombine::Sum);
      const bool allow_missing = (s.aggregate && s.aggregate->rules.allow_missing);

      std::vector<std::optional<double>> ys;
      for (const auto& slot : slots)
      {
        std::vector<std::optional<double>> daily;
        for (int day = slot.start; day < slot.end; day++)
        {
          const auto t =
              cellTime(ctx.product_day, day, s.hour, location, ctx.localtime, ctx.product_tz);
          const float v = cellValue(cell, location, t, ctx);
          if (v == kFloatMissing || !std::isfinite(v))
            daily.emplace_back(std::nullopt);
          else
            daily.emplace_back(v);
        }
        const auto value = combineSlot(daily, combine, allow_missing, s.min_value);
        ys.push_back(value);
        if (value)
        {
          vmin = std::min(vmin, *value);
          vmax = std::max(vmax, *value);
          // Bars start at 0, so the axis includes it
          if (s.type == "bar")
          {
            vmin = std::min(vmin, 0.0);
            vmax = std::max(vmax, 0.0);
          }
        }
      }
      values.push_back(ys);
    }

    // Plot area
    const double left = x + margin_left;
    const double right = x + width - margin_right;
    const double top = y + margin_top;
    const double bottom = y + height - margin_bottom;

    addCss(theGlobals, theState);

    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, group_cdt, attrs);

    // No values at all: no y axis and no lines
    std::optional<Axis> axis;
    if (vmin <= vmax)
      axis = niceAxis(vmin, vmax, y_axis.max_ticks);

    if (axis && grid_class)
    {
      for (double tick : axis->ticks)
      {
        const double ty = valueY(tick, *axis, top, bottom);
        auto line = stroked("line", *grid_class);
        line["attributes"]["x1"] = coord(left);
        line["attributes"]["y1"] = coord(ty);
        line["attributes"]["x2"] = coord(right);
        line["attributes"]["y2"] = coord(ty);
        group_cdt["tags"].PushBack(line);
      }
    }

    if (axis)
    {
      const double slot_width = (slots.empty() ? 0.0 : (right - left) / slots.size());
      for (std::size_t i = 0; i < series.size(); i++)
      {
        const auto& s = series[i];
        if (s.type == "bar")
        {
          for (const auto& bar : barRects(values[i], *axis, slot_width, s.width, s.offset))
          {
            const double ytop = valueY(bar.high, *axis, top, bottom);
            auto cdt = element("rect", s.css_class);
            cdt["attributes"]["x"] = coord(left + bar.x);
            cdt["attributes"]["y"] = coord(ytop);
            cdt["attributes"]["width"] = coord(bar.width);
            cdt["attributes"]["height"] = coord(valueY(bar.low, *axis, top, bottom) - ytop);
            cdt["attributes"]["fill"] = "black";
            group_cdt["tags"].PushBack(cdt);
          }
          continue;
        }
        if (s.type == "reference")
        {
          for (const auto& mark : referenceMarks(values[i], slot_width, s.width, s.offset))
          {
            const double ty = valueY(mark.low, *axis, top, bottom);
            auto cdt = stroked("line", s.css_class);
            cdt["attributes"]["x1"] = coord(left + mark.x);
            cdt["attributes"]["y1"] = coord(ty);
            cdt["attributes"]["x2"] = coord(left + mark.x + mark.width);
            cdt["attributes"]["y2"] = coord(ty);
            addDash(cdt, s.dash);
            group_cdt["tags"].PushBack(cdt);
          }
          continue;
        }
        for (const auto& run : polylines(values[i]))
        {
          // A single slot between missing ones is a zero length line with round caps
          auto points_run = run;
          if (run.size() == 1)
            points_run.push_back(run.front());
          std::string points;
          for (const auto& xy : points_run)
          {
            if (!points.empty())
              points += ' ';
            points += coord(dayX(static_cast<std::size_t>(xy.first), slots.size(), left, right));
            points += ',';
            points += coord(valueY(xy.second, *axis, top, bottom));
          }
          auto cdt = stroked("polyline", s.css_class);
          cdt["attributes"]["points"] = points;
          if (run.size() == 1)
            cdt["attributes"]["stroke-linecap"] = "round";
          addDash(cdt, s.dash);
          group_cdt["tags"].PushBack(cdt);
        }
      }
    }

    // The frame of the plot area
    auto frame = stroked("rect", frame_class);
    frame["attributes"]["x"] = coord(left);
    frame["attributes"]["y"] = coord(top);
    frame["attributes"]["width"] = coord(right - left);
    frame["attributes"]["height"] = coord(bottom - top);
    group_cdt["tags"].PushBack(frame);

    if (axis)
    {
      NumberFormat fmt;
      fmt.init(y_axis.format_json, page, base.language);
      // Without an explicit precision the decimals of the step, so labels never repeat
      if (!y_axis.format_json.isObject() || !y_axis.format_json.isMember("precision"))
        fmt.precision = stepDecimals(axis->ticks[1] - axis->ticks[0]);
      for (const auto i : labelIndices(axis->ticks.size(), y_axis.label_every))
      {
        const double tick = axis->ticks[i];
        group_cdt["tags"].PushBack(anchoredText(left + y_axis.dx,
                                                valueY(tick, *axis, top, bottom) + y_axis.dy,
                                                y_axis.css_class,
                                                format(tick, fmt),
                                                "end"));
      }
    }

    // The label of a slot is its first day
    for (std::size_t i = 0; i < slots.size(); i += static_cast<std::size_t>(x_axis.every))
    {
      const auto date = base.product_day.date() + slots[i].start;
      const Fmi::LocalDateTime t(date, Fmi::Hours(12), base.product_zone);
      group_cdt["tags"].PushBack(anchoredText(dayX(i, slots.size(), left, right),
                                              bottom + x_axis.dy,
                                              x_axis.css_class,
                                              formatTime(t, x_axis.format, TimeLocale(base.language, base.names)),
                                              "middle"));
    }

    if (title)
    {
      std::string txt;
      if (title->format)
      {
        // The period shown: from its first to its last day
        const auto first_day = base.product_day.date() + (slots.empty() ? 0 : slots.front().start);
        const auto last_day = base.product_day.date() + (slots.empty() ? 0 : slots.back().end - 1);
        const Fmi::LocalDateTime first(first_day, Fmi::Hours(12), base.product_zone);
        const Fmi::LocalDateTime last(last_day, Fmi::Hours(12), base.product_zone);
        txt = chartTitle(first, last, *title->format, title->range_format, TimeLocale(base.language, base.names));
      }
      else
      {
        auto langs = languageCandidates(base.language, base.default_language);
        langs.push_back(std::string());
        for (const auto& lang : langs)
        {
          const auto it = title->text.find(lang);
          if (it != title->text.end())
          {
            txt = it->second;
            break;
          }
        }
      }
      group_cdt["tags"].PushBack(anchoredText(
          (left + right) / 2, y + height + title->dy, title->css_class, txt, "middle"));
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

void ChartLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t ChartLayer::hash_value(const State& theState) const
{
  try
  {
    // Observations change without the layer changing
    std::vector<bool> observation_flags;
    for (const auto& s : series)
      observation_flags.push_back(s.observation);
    if (const auto uncacheable = uncacheableHash(observation_flags))
      return *uncacheable;

    auto hash = Layer::hash_value(theState);

    for (double v : {x, y, width, height, margin_left, margin_right, margin_top, margin_bottom})
      Fmi::hash_combine(hash, Fmi::hash_value(v));
    hash_location(hash, location);
    for (const auto& end : {from, to})
    {
      Fmi::hash_combine(hash, Fmi::hash_value(end.month_start));
      Fmi::hash_combine(hash, Fmi::hash_value(end.day));
      Fmi::hash_combine(hash, Fmi::hash_value(end.months));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(step)));
    for (const auto& s : series)
    {
      Fmi::hash_combine(hash, seriesModelHash(s, theState));
      Fmi::hash_combine(hash, Fmi::hash_value(s.type));
      Fmi::hash_combine(hash, Fmi::hash_value(s.producer));
      Fmi::hash_combine(hash, Fmi::hash_value(s.parameter));
      Fmi::hash_combine(hash, Fmi::hash_value(s.hour));
      Fmi::hash_combine(hash, Fmi::hash_value(s.localtime ? static_cast<int>(*s.localtime) : -1));
      Fmi::hash_combine(hash, Fmi::hash_value(s.aggregate.has_value()));
      if (s.aggregate)
        Fmi::hash_combine(hash, s.aggregate->hash_value());
      Fmi::hash_combine(hash, Fmi::hash_value(s.css_class));
      for (double d : s.dash)
        Fmi::hash_combine(hash, Fmi::hash_value(d));
      Fmi::hash_combine(hash, Fmi::hash_value(s.dash.size()));
      Fmi::hash_combine(hash, Fmi::hash_value(s.width));
      Fmi::hash_combine(hash, Fmi::hash_value(s.offset));
      if (s.min_value)
        Fmi::hash_combine(hash, Fmi::hash_value(*s.min_value));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(location.fmisid));
    Fmi::hash_combine(hash, Fmi::hash_value(x_axis.format));
    Fmi::hash_combine(hash, Fmi::hash_value(x_axis.every));
    Fmi::hash_combine(hash, Fmi::hash_value(x_axis.css_class));
    Fmi::hash_combine(hash, Fmi::hash_value(x_axis.dy));
    Fmi::hash_combine(hash, Fmi::hash_value(y_axis.max_ticks));
    Fmi::hash_combine(hash, Fmi::hash_value(y_axis.label_every));
    Fmi::hash_combine(hash, y_axis.format.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(y_axis.css_class));
    Fmi::hash_combine(hash, Fmi::hash_value(y_axis.dx));
    Fmi::hash_combine(hash, Fmi::hash_value(y_axis.dy));
    Fmi::hash_combine(hash, Fmi::hash_value(grid_class));
    Fmi::hash_combine(hash, Fmi::hash_value(frame_class));
    Fmi::hash_combine(hash, Fmi::hash_value(title.has_value()));
    if (title)
    {
      for (const auto& lang_text : title->text)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(lang_text.first));
        Fmi::hash_combine(hash, Fmi::hash_value(lang_text.second));
      }
      Fmi::hash_combine(hash, Fmi::hash_value(title->format));
      Fmi::hash_combine(hash, Fmi::hash_value(title->range_format));
      Fmi::hash_combine(hash, Fmi::hash_value(title->css_class));
      Fmi::hash_combine(hash, Fmi::hash_value(title->dy));
    }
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
