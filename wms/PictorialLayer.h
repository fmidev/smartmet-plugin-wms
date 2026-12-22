// ======================================================================
/*!
 * \brief Pictorial weather drawings: wave trains and wind marks
 *
 * The layer draws engraved style pictures of the weather where it is
 * rough: a train of crests on a high sea, a comb of curling lines in a
 * strong wind. The drawings are few and stand at fixed places of the map,
 * so that adjoining images draw the same pictures. See Pictorial*.h for
 * the drawings themselves.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "PictorialLattice.h"
#include "PictorialWaves.h"
#include "PictorialWind.h"
#include <grid-files/grid/Typedefs.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace QueryServer
{
class Query;
}  // namespace QueryServer

namespace Plugin
{
namespace Dali
{
class PictorialLayer : public Layer
{
 public:
  enum class Subject : std::uint8_t
  {
    Waves,
    Wind
  };

  // The data read at the nodes of the drawings
  struct Nodes
  {
    std::vector<std::size_t> position;  // in the node grid
    std::vector<double> lon;
    std::vector<double> lat;
    std::vector<double> value;      // wave height or wind speed, NaN if missing
    std::vector<double> direction;  // where the waves or the wind come from, NaN if unknown
    std::vector<char> land;

    std::size_t size() const { return position.size(); }
  };

  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;
  std::size_t hash_value(const State& theState) const override;

  void addGridParameterInfo(ParameterInfos& infos, const State& theState) const override;

 private:
  bool useGrid() const;
  std::vector<std::string> parameterNames() const;

  void readQuerydata(Nodes& theNodes, const Engine::Querydata::Q& theQ) const;
  void readGrid(Nodes& theNodes, const State& theState);
  std::shared_ptr<QueryServer::Query> gridQuery(const std::vector<std::string>& theNames,
                                                std::vector<std::string>& theSentNames,
                                                const T::Coordinate_vec& theCoordinates,
                                                const State& theState);

  Subject subject = Subject::Waves;

  // The parameters. The wave height is the parameter of the layer itself.
  std::optional<std::string> direction;
  std::optional<std::string> speed;
  std::optional<std::string> u;
  std::optional<std::string> v;
  std::optional<std::string> landparameter;

  Pictorial::Lattice lattice;
  Pictorial::WaveSettings waves;
  Pictorial::WindSettings wind;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
