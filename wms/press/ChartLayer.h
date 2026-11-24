// ======================================================================
/*!
 * \brief Press chart layer
 *
 * A small time series chart of one location over a period of days, e.g.
 * the monthly fractile graph of the newspaper weather page: daily minimum
 * and maximum temperatures of the month as thick lines, the climatological
 * normals as thin and dashed lines, or the monthly precipitation sums of a
 * year as bars with the normals as reference marks. Replaces the matplotlib
 * graphs of the press production.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/CellEval.h"
#include "press/ChartModel.h"
#include "press/TableModel.h"
#include <json/value.h>
#include <newbase/NFmiParameterName.h>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
class ChartLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  struct Series
  {
    std::string type = "line";            // line, bar or reference
    std::optional<std::string> producer;  // default: the layer producer
    std::string parameter;
    FmiParameterName param = kFmiBadParameter;
    int hour = 12;
    std::optional<LocalTimeMode> localtime;
    std::optional<CellAggregate> aggregate;
    std::string css_class = "series";
    std::vector<double> dash;
    double width = 0.8;  // bar and reference: fraction of the slot
    double offset = 0;   // bar and reference: shift from the slot centre, fraction of the slot
    std::optional<double> min_value;  // daily values below it are raised to it
    bool observation = false;         // the producer is an observation station type
  };

  struct XAxis
  {
    std::string format = "%-d";
    int every = 5;
    std::string css_class = "x_axis";
    double dy = 4;
  };

  struct YAxis
  {
    int max_ticks = 6;
    int label_every = 1;      // label every n-th tick from the lowest
    Json::Value format_json;  // resolved against the page settings when generating
    NumberFormat format;      // without page settings, for validation and hashing
    std::string css_class = "y_axis";
    double dx = -1.5;
    double dy = 1.5;
  };

  struct Title
  {
    std::map<std::string, std::string> text;  // per language, "" = all languages
    std::optional<std::string> format;
    std::optional<std::string> range_format;  // the first day of a period over several ranges
    std::string css_class = "title";
    double dy = 0;
  };

  double x = 0;
  double y = 0;
  double width = 0;
  double height = 0;
  double margin_left = 12;
  double margin_right = 2;
  double margin_top = 2;
  double margin_bottom = 8;
  TableLocation location;
  ChartPeriodEnd from{true, 0};
  ChartPeriodEnd to{false, 0};
  ChartStep step = ChartStep::Day;
  std::vector<Series> series;
  XAxis x_axis;
  YAxis y_axis;
  std::optional<std::string> grid_class;  // horizontal grid lines at the y ticks
  std::string frame_class = "frame";
  std::optional<Title> title;

 private:
  std::string seriesProducer(const Series& theSeries, const State& theState) const;
  std::string seriesProducer(const Json::Value& theSeriesJson, const State& theState) const;
  Engine::Querydata::Q seriesModel(const Series& theSeries, const State& theState) const;
  std::size_t seriesModelHash(const Series& theSeries, const State& theState) const;

};  // class ChartLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
