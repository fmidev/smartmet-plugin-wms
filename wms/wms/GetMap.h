#pragma once

#include <json/value.h>
#include <macgyver/DateTime.h>
#include <spine/Value.h>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet::Engine::Querydata
{
class Engine;
}  // namespace SmartMet::Engine::Querydata
namespace SmartMet::Plugin::OGC
{
class Layer;
using SharedLayer = std::shared_ptr<Layer>;
}  // namespace SmartMet::Plugin::OGC
namespace SmartMet::Plugin::WMS
{
class Config;
}  // namespace SmartMet::Plugin::WMS
namespace SmartMet::Spine::HTTP
{
class Request;
}  // namespace SmartMet::Spine::HTTP

namespace SmartMet
{
namespace Plugin
{
namespace WMS
{
// struct for map info
struct tag_map_info
{
  std::string name;
  std::string style;

  tag_map_info(std::string n, std::string s) : name(std::move(n)), style(std::move(s)) {}
};

struct tag_get_map_request_options
{
  std::vector<tag_map_info> map_info_vector;

  Spine::BoundingBox bbox;  // contains crs
  std::string format;
  std::string version;
  // optional
  bool transparent = true;  // false only if TRANSPARENT=FALSE is given
  struct tab_bgcolor
  {
    unsigned int red = 0;
    unsigned int green = 0;
    unsigned int blue = 0;
  } bgcolor;
  std::string exceptions;
  std::optional<Fmi::DateTime> reference_time;
  std::optional<Fmi::DateTime> time;  // not set for the current time
  std::optional<int> elevation;
  std::optional<std::string> member;  // DIM_MEMBER
  unsigned int width = 0;
  unsigned int height = 0;
  std::optional<int> interval_start;
  std::optional<int> interval_end;

  bool debug = false;
};

class GetMap
{
 public:
  explicit GetMap(const Config& theConfig);

  void parseHTTPRequest(const Engine::Querydata::Engine& theQEngine,
                        Spine::HTTP::Request& theRequest);

  std::vector<Json::Value> jsons() const;
  std::vector<std::string> styles() const;
  std::vector<std::string> layerNames() const;

  // True if DIM_INTERVAL_START or DIM_INTERVAL_END was given. Otherwise each layer of a
  // multi-layer request gets its own default interval (see Handler::wmsPreprocessLayers)
  bool hasRequestedInterval() const
  {
    return itsParameters.interval_start || itsParameters.interval_end;
  }

  // Validate the time, reference time and elevation and resolve the current time. Must be called
  // after query string substitutions with the layers whose dimensions apply to the expanded
  // products, one for each requested layer.
  // Returns the time of each layer and the warnings on using default values.
  struct ResolvedDimensions
  {
    std::vector<std::string> times;  // empty for layers without times
    std::vector<std::string> warnings;
  };
  ResolvedDimensions validateDimensions(Spine::HTTP::Request& theRequest,
                                        const std::vector<OGC::SharedLayer>& theLayers) const;

  // Restrict a GetFeatureInfo request to its QUERY_LAYERS. Must be called before
  // parseHTTPRequest.
  void selectQueryLayers(Spine::HTTP::Request& theRequest) const;

  // The background color as #RRGGBB if TRANSPARENT=FALSE was requested, otherwise empty
  std::string background() const;

 private:
  std::string validateLayers(const std::vector<std::string>& layers) const;
  void validateStyles(const std::vector<std::string>& layers,
                      std::vector<std::string>& styles,
                      const std::string& styles_opt) const;
  void parseImageSize(const Spine::HTTP::Request& theRequest);
  void parseColors(const Spine::HTTP::Request& theRequest);
  void parseReferenceTime(Spine::HTTP::Request& theRequest, const std::string& layer_origintime);
  void parseTimes(const Spine::HTTP::Request& theRequest);
  void parseIntervals(const Spine::HTTP::Request& theRequest);
  void addIntervalParameters(Spine::HTTP::Request& theRequest, const std::string& layerName) const;
  std::string resolveTime(const OGC::Layer& theLayer, const std::string& theLayerName) const;
  void addDefaultValueWarnings(const Spine::HTTP::Request& theRequest,
                               const OGC::Layer& theLayer,
                               const std::string& theTime,
                               std::vector<std::string>& theWarnings) const;

  tag_get_map_request_options itsParameters;
  std::string itsFilename;

  const Config& itsConfig;
};

}  // namespace WMS
}  // namespace Plugin
}  // namespace SmartMet
