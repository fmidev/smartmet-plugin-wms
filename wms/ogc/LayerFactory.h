// ======================================================================
/*!
 * \brief A Web Maps Service Layer Factory data structure
 *
 * Characteristics:
 *
 *  -
 *  -
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include <json/forwards.h>
#include <list>
#include <string>

namespace SmartMet::Plugin::OGC
{
class LayerConfig;
}  // namespace SmartMet::Plugin::OGC

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
class LayerFactory
{
 public:
  static std::list<SharedLayer> createLayers(const std::string& theFileName,
                                             const std::string& theFullLayerName,
                                             const std::string& theNamespace,
                                             const std::string& theCustomer,
                                             const LayerConfig& theConfig);

  // Create a layer from an already expanded product, for example after query string
  // substitutions. Returns an empty pointer if the layer has no data.
  static SharedLayer createLayer(const Json::Value& theProduct,
                                 const Layer& theConfiguredLayer,
                                 const LayerConfig& theConfig);

  // Summary of the product settings which determine the dimensions of the layer. If the summary
  // changes, so may the available times, reference times and elevations.
  static std::string dimensionKey(const Json::Value& theProduct);

  // True if a query string substitution of the named setting may change the dimensions
  static bool isDimensionSetting(const std::string& theName);

 private:
  static SharedLayer createLayer(Json::Value& root,
                                 const std::string& theFileName,
                                 const std::string& theFullLayerName,
                                 const std::string& theNamespace,
                                 const std::string& theCustomer,
                                 const LayerConfig& theConfig);
};

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
