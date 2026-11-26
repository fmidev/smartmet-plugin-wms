//======================================================================

#include "LocationLayer.h"
#include "Hash.h"
#include "JsonTools.h"
#include "LabelPlacement.h"
#include "Layer.h"
#include "Projection.h"
#include "Select.h"
#include "State.h"
#include "TextUtility.h"
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <engines/gis/Engine.h>
#include <engines/gis/MapOptions.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <gis/Types.h>
#include <json/value.h>
#include <locus/QueryOptions.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/NearTree.h>
#include <macgyver/StringConversion.h>
#include <spine/Location.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <list>
#include <memory>
#include <ogr_geometry.h>
#include <ogr_spatialref.h>
#include <utility>
#include <variant>

namespace SmartMet
{
class XY
{
 public:
  XY(double theX, double theY) : itsX(theX), itsY(theY) {}
  double x() const { return itsX; }
  double y() const { return itsY; }

 private:
  double itsX;
  double itsY;
};

namespace Plugin
{
namespace Dali
{

// ======================================================================
// Local helpers for parsing LabelConfig from JSON
// ======================================================================

namespace
{

// Parse the label placement algorithm name
PlacementAlgorithm parse_placement_algorithm(const std::string& algo_str)
{
  if (algo_str == "none")
    return PlacementAlgorithm::None;
  if (algo_str == "fixed")
    return PlacementAlgorithm::Fixed;
  if (algo_str == "greedy")
    return PlacementAlgorithm::Greedy;
  if (algo_str == "priority-greedy")
    return PlacementAlgorithm::PriorityGreedy;
  if (algo_str == "simulated-annealing")
    return PlacementAlgorithm::SimulatedAnnealing;
  throw Fmi::Exception(BCP, "Unknown label placement algorithm '" + algo_str + "'");
}

// Parse the simulated annealing settings
void parseAnnealingConfig(Json::Value& sa_json, LabelConfig& cfg)
{
  if (!sa_json.isNull())
  {
    if (!sa_json.isObject())
      throw Fmi::Exception(BCP, "LocationLayer 'label.simulated_annealing' must be an object");
    JsonTools::remove_int(cfg.sa_iterations, sa_json, "iterations");
    // The iterations can be set in the query string, each one moves a label and rescores it
    if (cfg.sa_iterations > 1000000)
      throw Fmi::Exception(
          BCP, "LocationLayer 'label.simulated_annealing.iterations' must be <= 1000000");
    JsonTools::remove_double(cfg.sa_initial_temp, sa_json, "initial_temperature");
    JsonTools::remove_double(cfg.sa_cooling_rate, sa_json, "cooling_rate");
    JsonTools::remove_double(cfg.sa_overlap_weight, sa_json, "overlap_weight");
    JsonTools::remove_double(cfg.sa_position_weight, sa_json, "position_weight");
  }
}

// Parse a population-based style class
LabelStyleClass parseStyleClass(const Json::Value& cls_json)
{
  LabelStyleClass cls;
  if (cls_json.isMember("lolimit"))
    cls.lolimit = cls_json["lolimit"].asDouble();
  if (cls_json.isMember("hilimit"))
    cls.hilimit = cls_json["hilimit"].asDouble();
  if (cls_json.isMember("font_size"))
    cls.font_size = cls_json["font_size"].asDouble();
  if (cls_json.isMember("font_weight"))
    cls.font_weight = cls_json["font_weight"].asString();
  if (cls_json.isMember("fill"))
    cls.fill = cls_json["fill"].asString();
  // Per-class symbol obstacle override.  symbol_size is the alias
  // for symmetric markers; explicit width/height parsed afterwards
  // override it.  Mirrors the top-level LabelConfig parsing.
  if (cls_json.isMember("symbol_size"))
  {
    const double s = cls_json["symbol_size"].asDouble();
    cls.symbol_width = s;
    cls.symbol_height = s;
  }
  if (cls_json.isMember("symbol_width"))
    cls.symbol_width = cls_json["symbol_width"].asDouble();
  if (cls_json.isMember("symbol_height"))
    cls.symbol_height = cls_json["symbol_height"].asDouble();
  return cls;
}

// Parse the population-based style classes
void parseStyleClasses(const Json::Value& classes_json, LabelConfig& cfg)
{
  if (!classes_json.isNull())
  {
    if (!classes_json.isArray())
      throw Fmi::Exception(BCP, "LocationLayer 'label.classes' must be a JSON array");
    for (const auto& cls_json : classes_json)
    {
      cfg.classes.push_back(parseStyleClass(cls_json));
    }
  }
}

LabelConfig parseLabelConfig(Json::Value& json, const Config& /*config*/)
{
  LabelConfig cfg;

  if (json.isNull())
    return cfg;

  if (!json.isObject())
    throw Fmi::Exception(BCP, "LocationLayer 'label' setting must be a JSON object");

  // Algorithm
  std::string algo_str = "none";
  JsonTools::remove_string(algo_str, json, "algorithm");
  cfg.algorithm = parse_placement_algorithm(algo_str);

  // Geometry
  JsonTools::remove_int(cfg.candidates, json, "candidates");
  JsonTools::remove_double(cfg.offset, json, "offset");

  // Marker obstacle.  symbol_size is a shorthand alias for symmetric
  // markers: it just sets both width and height to the same value.
  // Explicit symbol_width/symbol_height parsed afterwards override the
  // shorthand, so a user can mix them (e.g. size=8, override width=10).
  if (json.isMember("symbol_size"))
  {
    double sym_size = 0.0;
    JsonTools::remove_double(sym_size, json, "symbol_size");
    cfg.symbol_width = sym_size;
    cfg.symbol_height = sym_size;
  }
  JsonTools::remove_double(cfg.symbol_width, json, "symbol_width");
  JsonTools::remove_double(cfg.symbol_height, json, "symbol_height");
  JsonTools::remove_double(cfg.symbol_margin, json, "symbol_margin");

  // Free-space bias
  JsonTools::remove_double(cfg.free_space_weight, json, "free_space_weight");
  JsonTools::remove_double(cfg.free_space_radius, json, "free_space_radius");

  // Population bucketing for priority-greedy
  JsonTools::remove_double(cfg.priority_bucket_ratio, json, "priority_bucket_ratio");

  // Cross-platform stability for placement
  JsonTools::remove_double(cfg.bbox_padding, json, "bbox_padding");
  {
    int q = static_cast<int>(cfg.bbox_quantum);
    JsonTools::remove_int(q, json, "bbox_quantum");
    if (q < 0)
      throw Fmi::Exception(BCP, "LocationLayer 'label.bbox_quantum' must be >= 0");
    cfg.bbox_quantum = static_cast<unsigned int>(q);
  }

  // Style
  JsonTools::remove_string(cfg.font_family, json, "font_family");
  JsonTools::remove_double(cfg.font_size, json, "font_size");
  JsonTools::remove_string(cfg.font_weight, json, "font_weight");
  JsonTools::remove_string(cfg.fill, json, "fill");
  JsonTools::remove_string(cfg.stroke, json, "stroke");
  JsonTools::remove_double(cfg.stroke_width, json, "stroke_width");
  JsonTools::remove_double(cfg.stroke_opacity, json, "stroke_opacity");
  JsonTools::remove_int(cfg.max_labels, json, "max_labels");
  JsonTools::remove_bool(cfg.marker_eviction, json, "marker_eviction");

  // Fixed-specific
  JsonTools::remove_string(cfg.fixed_position, json, "fixed_position");

  // Country constraint: keep labels out of foreign territory.  The boolean
  // toggles it; the source fields select which PostGIS layer supplies the
  // country polygons (defaults target Natural Earth admin_0_countries with
  // iso_a2 codes, matching the borders maps used by existing products).
  JsonTools::remove_bool(cfg.country_constraint, json, "country_constraint");
  JsonTools::remove_string(cfg.country_schema, json, "country_schema");
  JsonTools::remove_string(cfg.country_table, json, "country_table");
  JsonTools::remove_string(cfg.country_field, json, "country_field");
  JsonTools::remove_string(cfg.country_pgname, json, "country_pgname");

  // SA sub-object
  auto sa_json = JsonTools::remove(json, "simulated_annealing");
  parseAnnealingConfig(sa_json, cfg);

  // Population-based style classes
  auto classes_json = JsonTools::remove(json, "classes");
  parseStyleClasses(classes_json, cfg);

  return cfg;
}

std::size_t hashLabelConfig(const LabelConfig& cfg)
{
  std::size_t hash = 0;
  Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(cfg.algorithm)));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.candidates));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.offset));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.symbol_width));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.symbol_height));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.symbol_margin));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.bbox_padding));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.bbox_quantum));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.font_family));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.font_size));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.font_weight));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.fill));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.stroke));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.stroke_width));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.stroke_opacity));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.max_labels));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.marker_eviction));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.fixed_position));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.sa_iterations));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.sa_initial_temp));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.sa_cooling_rate));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.sa_overlap_weight));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.sa_position_weight));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.free_space_weight));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.free_space_radius));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.priority_bucket_ratio));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.country_constraint));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.country_schema));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.country_table));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.country_field));
  Fmi::hash_combine(hash, Fmi::hash_value(cfg.country_pgname));
  for (const auto& cls : cfg.classes)
  {
    // A missing lower limit means -inf and a missing upper limit +inf
    const auto inf = std::numeric_limits<double>::infinity();
    Fmi::hash_combine(hash, Fmi::hash_value(cls.lolimit ? *cls.lolimit : -inf));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.hilimit ? *cls.hilimit : inf));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.font_size));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.font_weight));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.fill));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.symbol_width));
    Fmi::hash_combine(hash, Fmi::hash_value(cls.symbol_height));
  }
  return hash;
}

// Emit a <text> SVG element (and optional halo) as top-level layers.
// Text content must travel via layer.cdata, which the SVG template only
// renders at the layer level — nested entries in layer.tags do not get
// their cdata expanded, see NumberLayer.cpp for the same pattern.
void emitText(CTPP::CDT& theLayersCdt,
              const PlacedLabel& pl,
              const LabelConfig& cfg,
              double x, double y)
{
  // Halo / stroke pass (renders first → visually behind fill text)
  if (cfg.stroke_width > 0 && !cfg.stroke.empty())
  {
    CTPP::CDT halo(CTPP::CDT::HASH_VAL);
    halo["start"] = "<text";
    halo["end"] = "</text>";
    halo["cdata"] = Fmi::safexmlescape(pl.text);
    halo["attributes"]["x"] = Fmi::to_string(lround(x));
    halo["attributes"]["y"] = Fmi::to_string(lround(y));
    halo["attributes"]["font-family"] = cfg.font_family;
    halo["attributes"]["font-size"] = Fmi::to_string(pl.font_size);
    if (pl.font_weight != "normal")
      halo["attributes"]["font-weight"] = pl.font_weight;
    halo["attributes"]["stroke"] = cfg.stroke;
    halo["attributes"]["stroke-width"] = Fmi::to_string(cfg.stroke_width);
    halo["attributes"]["stroke-opacity"] = Fmi::to_string(cfg.stroke_opacity);
    halo["attributes"]["stroke-linejoin"] = "round";
    halo["attributes"]["fill"] = "none";
    halo["attributes"]["xml:space"] = "preserve";
    theLayersCdt.PushBack(halo);
  }

  // Fill / foreground pass
  CTPP::CDT text(CTPP::CDT::HASH_VAL);
  text["start"] = "<text";
  text["end"] = "</text>";
  text["cdata"] = Fmi::safexmlescape(pl.text);
  text["attributes"]["x"] = Fmi::to_string(lround(x));
  text["attributes"]["y"] = Fmi::to_string(lround(y));
  text["attributes"]["font-family"] = cfg.font_family;
  text["attributes"]["font-size"] = Fmi::to_string(pl.font_size);
  if (pl.font_weight != "normal")
    text["attributes"]["font-weight"] = pl.font_weight;
  text["attributes"]["fill"] = pl.fill;
  text["attributes"]["xml:space"] = "preserve";
  theLayersCdt.PushBack(text);
}

// A WGS84 rectangle used to drop locations cheaply before projecting them
struct LonLatPrefilter
{
  bool active = false;
  double lon_min = 0;
  double lon_max = 0;
  double lat_min = 0;
  double lat_max = 0;
  bool lon_wraps = false;

  // Cheap O(1) box check
  bool rejects(double lon, double lat) const
  {
    if (!active)
      return false;
    if (lat < lat_min || lat > lat_max)
      return true;
    return (!lon_wraps && (lon < lon_min || lon > lon_max));
  }
};

// WGS84 prefilter: inverse-project a few sample points along the
// buffered image bbox edge to estimate a (possibly loose) WGS84
// rectangle.  Then a cheap lon/lat box check can drop most of a
// 200k-entry keyword list before we pay for the full projection.
LonLatPrefilter wgs84_prefilter(const Fmi::SpatialReference& crs,
                                const Fmi::Box& box,
                                double bx1,
                                double by1,
                                double bx2,
                                double by2)
{
  LonLatPrefilter filter;
  Fmi::CoordinateTransformation invtransformation(crs, "WGS84");
  // Sample 12 points around the buffered bbox boundary.  Four
  // corners plus midpoints of each edge handles the bow-shaped
  // distortion of most projections; doesn't cover poles correctly
  // but does cover everything else with a slight overestimate
  // that is fine for a prefilter.
  std::vector<double> sx{bx1,
                         bx2,
                         bx1,
                         bx2,
                         (bx1 + bx2) / 2,
                         (bx1 + bx2) / 2,
                         bx1,
                         bx2,
                         (bx1 + 3 * bx2) / 4,
                         (3 * bx1 + bx2) / 4,
                         (bx1 + 3 * bx2) / 4,
                         (3 * bx1 + bx2) / 4};
  std::vector<double> sy{
      by1, by1, by2, by2, by1, by2, (by1 + by2) / 2, (by1 + by2) / 2, by1, by1, by2, by2};
  for (size_t i = 0; i < sx.size(); i++)
    box.itransform(sx[i], sy[i]);       // image px → CRS
  invtransformation.transform(sx, sy);  // CRS → WGS84
  filter.lon_min = filter.lon_max = sx[0];
  filter.lat_min = filter.lat_max = sy[0];
  for (size_t i = 1; i < sx.size(); i++)
  {
    filter.lon_min = std::min(sx[i], filter.lon_min);
    filter.lon_max = std::max(sx[i], filter.lon_max);
    filter.lat_min = std::min(sy[i], filter.lat_min);
    filter.lat_max = std::max(sy[i], filter.lat_max);
  }
  // If the buffered region spans more than ~180° of longitude we
  // are most likely viewing a hemispheric / world projection where
  // the four-corner inverse projects to a wrap-crossing rectangle.
  // Disable longitude prefilter in that case.
  filter.lon_wraps = (filter.lon_max - filter.lon_min) > 180.0;

  // A pole inside the image is not on its edges: the latitudes then reach the pole and all
  // longitudes are possible.
  Fmi::CoordinateTransformation transformation("WGS84", crs);
  for (const double pole : {90.0, -90.0})
  {
    double x = 0;
    double y = pole;
    if (!transformation.transform(x, y))
      continue;
    box.transform(x, y);
    if (x < bx1 || x > bx2 || y < by1 || y > by2)
      continue;
    if (pole > 0)
      filter.lat_max = pole;
    else
      filter.lat_min = pole;
    filter.lon_wraps = true;
  }
  filter.active = true;
  return filter;
}

// Store only the fields needed for symbol selection and label placement;
// this avoids taking a type dependency on the internal location list type.
struct AcceptedLocation
{
  double x = 0;
  double y = 0;
  std::string name;
  std::string feature;
  std::string iso2;  // country code, for the optional country constraint
  int population = 0;
};

// Filter the locations by the buffered image bbox and mindistance, collecting the accepted
// locations and their pixel coordinates
std::vector<AcceptedLocation> accept_locations(const Spine::LocationList& locations,
                                               const LonLatPrefilter& prefilter,
                                               const Fmi::CoordinateTransformation& transformation,
                                               const Fmi::Box& box,
                                               double bx1,
                                               double by1,
                                               double bx2,
                                               double by2,
                                               double mindistance,
                                               const std::set<std::string>& countries,
                                               const std::set<std::string>& features)
{
  std::vector<AcceptedLocation> accepted;

  Fmi::NearTree<XY> selected_coordinates;

  std::size_t counter = 0;
  for (const auto& location : locations)
  {
    if ((++counter & 255) == 0)
      Fmi::check_cancelled();

    // Country and feature code filters. Countries are stored in lower case.
    if (!countries.empty() && countries.count(Fmi::ascii_tolower_copy(location->iso2)) == 0)
      continue;
    if (!features.empty() && features.count(location->feature) == 0)
      continue;

    // WGS84 prefilter (cheap O(1) box check; runs once per location).
    if (prefilter.rejects(location->longitude, location->latitude))
      continue;

    double x = location->longitude;
    double y = location->latitude;
    transformation.transform(x, y);
    box.transform(x, y);

    // Buffered image bbox check.  When pan_invariant is off the
    // margin is 0 and this is the original strict-bbox skip.
    if (x < bx1 || x > bx2 || y < by1 || y > by2)
      continue;

    XY xy(x, y);
    if (mindistance > 0)
    {
      if (selected_coordinates.nearest(xy, mindistance))
        continue;
      selected_coordinates.insert(xy);
    }

    accepted.push_back(
        {x, y, location->name, location->feature, location->iso2, location->population});
  }
  return accepted;
}

// A country polygon with its id and envelope
struct CountryPoly
{
  int id = -1;
  OGRGeometryPtr geom;
  OGREnvelope env;
};

// The country polygons indexed by a small integer id per iso2 code
struct CountryPolygons
{
  std::map<std::string, int> iso2_to_id;
  std::vector<CountryPoly> polys;
};

// Fetch the country polygons in WGS84 and index them by a small integer id per iso2 code
CountryPolygons load_country_polygons(const State& theState,
                                      const LabelConfig& label_config,
                                      const Fmi::SpatialReference& wgs84)
{
  CountryPolygons countries;

  Engine::Gis::MapOptions opts;
  opts.pgname = label_config.country_pgname;
  opts.schema = label_config.country_schema;
  opts.table = label_config.country_table;
  opts.fieldnames.insert(label_config.country_field);

  const auto& gis = theState.getGisEngine();
  const auto features = gis.getFeatures(wgs84, opts);
  for (const auto& feature : features)
  {
    if (!feature->geom || feature->geom->IsEmpty() != 0)
      continue;
    const auto it = feature->attributes.find(label_config.country_field);
    if (it == feature->attributes.end())
      continue;
    const auto* iso2 = std::get_if<std::string>(&it->second);
    if (iso2 == nullptr || iso2->empty())
      continue;

    // Assign (or reuse) the id for this country.  A country may
    // appear as several feature rows; they all share one id.
    int id = 0;
    const auto mit = countries.iso2_to_id.find(*iso2);
    if (mit == countries.iso2_to_id.end())
    {
      id = static_cast<int>(countries.iso2_to_id.size());
      countries.iso2_to_id.emplace(*iso2, id);
    }
    else
      id = mit->second;

    CountryPoly cp;
    cp.id = id;
    cp.geom = feature->geom;
    cp.geom->getEnvelope(&cp.env);
    countries.polys.push_back(std::move(cp));
  }
  return countries;
}

// True if the WGS84 point lies in a country other than the given one
bool in_foreign_country(const std::vector<CountryPoly>& country_polys,
                        int region_id,
                        double wx,
                        double wy)
{
  for (const auto& cp : country_polys)
  {
    if (cp.id == region_id)
      continue;  // a label may always sit on its own country
    if (wx < cp.env.MinX || wx > cp.env.MaxX || wy < cp.env.MinY || wy > cp.env.MaxY)
      continue;  // cheap envelope reject before point-in-polygon
    if (Fmi::OGR::inside(*cp.geom, wx, wy))
      return true;  // a sampled point lies in a foreign country
  }
  return false;
}

// Feasibility predicate: reject a candidate box if any of its
// representative points (centroid + corners) falls inside a country
// polygon whose id differs from the location's own country id.  Sea,
// unlabelled land and the home country are all allowed.
FeasibilityFn country_feasibility(const Fmi::Box& box,
                                  const Fmi::CoordinateTransformation& to_wgs84,
                                  const std::vector<CountryPoly>& country_polys)
{
  return
      [&box, &to_wgs84, &country_polys](const LabelCandidate& cand, const LabelBBox& bbox) -> bool
  {
    if (cand.region_id < 0)
      return true;  // home country unknown → impose nothing

    const double xs[5] = {(bbox.x1 + bbox.x2) / 2.0, bbox.x1, bbox.x2, bbox.x1, bbox.x2};
    const double ys[5] = {(bbox.y1 + bbox.y2) / 2.0, bbox.y1, bbox.y1, bbox.y2, bbox.y2};
    for (int p = 0; p < 5; p++)
    {
      double wx = xs[p];
      double wy = ys[p];
      box.itransform(wx, wy);  // image pixels → map CRS
      if (!to_wgs84.transform(wx, wy))
        continue;  // unprojectable point → can't judge, allow
      if (in_foreign_country(country_polys, cand.region_id, wx, wy))
        return false;
    }
    return true;
  };
}

// Label placement candidate for an accepted location
LabelCandidate make_label_candidate(const AcceptedLocation& al,
                                    const LabelConfig& label_config,
                                    const std::map<std::string, int>& iso2_to_id)
{
  // Marker is centered on the anchor with overflow=visible.  Symbol
  // size is resolved per-candidate so different population classes
  // can use different marker sizes (e.g. small dots for villages,
  // larger dots for cities).
  const unsigned int quantum = label_config.bbox_quantum;

  LabelCandidate cand;
  cand.anchor_x = al.x;
  cand.anchor_y = al.y;
  cand.text = al.name;
  cand.population = static_cast<double>(al.population);
  cand.font_size = label_config.effective_font_size(cand.population);
  cand.font_weight = label_config.effective_font_weight(cand.population);
  cand.fill = label_config.effective_fill(cand.population);

  // Home country id for the constraint (-1 = unknown → unconstrained).
  if (label_config.country_constraint)
  {
    const auto it = iso2_to_id.find(al.iso2);
    cand.region_id = (it != iso2_to_id.end()) ? it->second : -1;
  }

  text_style_t style;
  style.fontfamily = label_config.font_family;
  style.fontsize = Fmi::to_string(lround(cand.font_size));
  style.fontweight = cand.font_weight;
  const auto dim = getTextDimension(al.name, style);
  cand.label_w = dim.width;
  cand.label_h = dim.height;
  cand.y_bearing = dim.y_bearing;

  // Round dimensions up to the next multiple of quantum.  This
  // absorbs sub-pixel font-metric drift between platforms (Rocky10
  // vs RHEL9 fontconfig substitution) so the first overlap test
  // doesn't flip and cascade through the rest of the placement.
  if (quantum > 1)
  {
    cand.label_w = ((cand.label_w + quantum - 1) / quantum) * quantum;
    cand.label_h = ((cand.label_h + quantum - 1) / quantum) * quantum;
  }

  const double cand_sym_half_w =
      label_config.effective_symbol_width(cand.population) / 2.0 + label_config.symbol_margin;
  const double cand_sym_half_h =
      label_config.effective_symbol_height(cand.population) / 2.0 + label_config.symbol_margin;
  if (cand_sym_half_w > 0.0 && cand_sym_half_h > 0.0)
  {
    cand.obstacle = {al.x - cand_sym_half_w,
                     al.y - cand_sym_half_h,
                     al.x + cand_sym_half_w,
                     al.y + cand_sym_half_h};
  }
  return cand;
}

// Position-aware baseline so the visible *letter body* touches
// the marker on the side facing it (rather than the bbox, which
// includes descender extent).  Descenders for above-labels then
// hang into the empty area below the body without affecting how
// the body's vertical position lines up across labels:
//   - ABOVE the anchor (NE/NW/N/...): baseline = bbox.y2
//     (body bottom at marker top edge; descender extends below)
//   - BELOW the anchor (SE/SW/S/...): baseline = bbox.y1 + ascent
//     (body top at marker bottom edge; descender extends below
//     bbox into open space)
//   - SIDE (E/W): body centred on the anchor (baseline = ay + ascent/2)
// ascent is recovered from y_bearing (= -ascent in cairo).
double label_baseline(const PlacedLabel& pl, double ay)
{
  const auto y_bearing = static_cast<double>(pl.y_bearing);
  double text_y = ay - y_bearing / 2.0;
  if (pl.bbox.y2 <= ay)
    text_y = pl.bbox.y2;
  else if (pl.bbox.y1 >= ay)
    text_y = pl.bbox.y1 - y_bearing;
  return text_y;
}

// The marker symbol of the location; selection attributes are added to the tag
std::string marker_symbol(CTPP::CDT& theGlobals,
                          CTPP::CDT& tag_cdt,
                          const State& theState,
                          const AcceptedLocation& al,
                          const std::optional<std::string>& symbol,
                          const std::map<std::string, std::vector<AttributeSelection>>& symbols)
{
  std::string iri;

  if (symbol)
    iri = *symbol;

  if (!symbols.empty())
  {
    auto feature_selection = symbols.find(al.feature);
    if (feature_selection == symbols.end())
      feature_selection = symbols.find("default");
    if (feature_selection != symbols.end())
    {
      auto selection =
          Select::attribute(feature_selection->second, static_cast<double>(al.population));
      if (selection)
      {
        if (selection->symbol)
          iri = *selection->symbol;
        theState.addAttributes(theGlobals, tag_cdt, selection->attributes);
      }
    }
  }
  return iri;
}

// Run label placement on the accepted locations. Text dimensions are measured here so that
// the pure placement algorithms in LabelPlacement.cpp have no TextUtility dependency.
std::vector<PlacedLabel> place_labels(const std::vector<AcceptedLocation>& accepted,
                                      const LabelConfig& label_config,
                                      const Fmi::SpatialReference& crs,
                                      const Fmi::Box& box,
                                      const State& theState)
{
  // ----------------------------------------------------------------
  // Country constraint dataset (optional).  Fetch the country polygons
  // once and index them by a small integer id per iso2 code.  The
  // feasibility predicate built below tests candidate label boxes
  // against these polygons so that no label is placed inside a country
  // other than its own.
  //
  // The polygons are fetched and tested in WGS84, NOT in the map CRS:
  // the whole world's borders are loaded, and projecting far-away
  // geometry (e.g. all of Russia) into a local CRS such as ETRS-TM35FIN
  // produces degenerate coordinates that break the point-in-polygon
  // test.  Working in lon/lat keeps every polygon well-formed; the
  // predicate inverse-projects each sampled label pixel to WGS84.
  // ----------------------------------------------------------------
  Fmi::SpatialReference wgs84("WGS84");
  Fmi::CoordinateTransformation to_wgs84(crs, wgs84);

  CountryPolygons countries;
  if (label_config.country_constraint)
    countries = load_country_polygons(theState, label_config, wgs84);

  // Feasibility predicate, empty when the constraint is off or no polygons were found
  // → no restriction.
  FeasibilityFn feasible;
  if (label_config.country_constraint && !countries.polys.empty())
    feasible = country_feasibility(box, to_wgs84, countries.polys);

  std::vector<LabelCandidate> label_candidates;
  label_candidates.reserve(accepted.size());

  for (const auto& al : accepted)
    label_candidates.push_back(make_label_candidate(al, label_config, countries.iso2_to_id));

  return placeLabels(label_config,
                     std::move(label_candidates),
                     static_cast<double>(box.width()),
                     static_cast<double>(box.height()),
                     feasible);
}

// Add the marker of the location, returns true if a marker was added
bool add_marker(CTPP::CDT& marker_cdt,
                CTPP::CDT& theGlobals,
                State& theState,
                const AcceptedLocation& al,
                const std::optional<std::string>& symbol,
                const std::map<std::string, std::vector<AttributeSelection>>& symbols)
{
  CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
  tag_cdt["start"] = "<use";
  tag_cdt["end"] = "/>";

  std::string iri = marker_symbol(theGlobals, tag_cdt, theState, al, symbol, symbols);

  if (!iri.empty())
  {
    if (theState.addId(iri))
      theGlobals["includes"][iri] = theState.getSymbol(iri);

    tag_cdt["attributes"]["xlink:href"] = "#" + iri;
    tag_cdt["attributes"]["x"] = Fmi::to_string(lround(al.x));
    tag_cdt["attributes"]["y"] = Fmi::to_string(lround(al.y));

    marker_cdt["tags"].PushBack(tag_cdt);
    return true;
  }
  return false;
}

// Automatic placement margin for pan invariant placement
double auto_margin(double mindistance, const LabelConfig& label_config)
{
  double m = mindistance;
  m = std::max(label_config.free_space_radius, m);
  // Allow space for a wide label and the symbol obstacle.
  // 256 px is a generous bound on label width; safety = 32 px.
  m += 256.0;
  m += label_config.symbol_width / 2.0 + label_config.symbol_margin;
  m += 32.0;
  return m;
}

// Emit the placed labels in reverse input order, skipping invisible anchors
void emit_labels(CTPP::CDT& theLayersCdt,
                 const std::vector<PlacedLabel>& placed_labels,
                 const std::vector<AcceptedLocation>& accepted,
                 const LabelConfig& label_config,
                 const std::function<bool(size_t)>& anchorVisible)
{
  for (size_t i = placed_labels.size(); i-- > 0;)
  {
    const auto& pl = placed_labels[i];
    if (!pl.placed)
      continue;
    if (!anchorVisible(i))
      continue;

    // Position-aware baseline so the visible *letter body* touches the marker
    const double text_y = label_baseline(pl, accepted[i].y);

    const double text_x = pl.bbox.x1;
    emitText(theLayersCdt, pl, label_config, text_x, text_y);
  }
}

}  // anonymous namespace

// ======================================================================
// LocationLayer::init
// ======================================================================

void LocationLayer::init(Json::Value& theJson,
                         const State& theState,
                         const Config& theConfig,
                         const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Location-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    // Extract member values

    JsonTools::remove_string(keyword, theJson, "keyword");
    JsonTools::remove_double(mindistance, theJson, "mindistance");
    JsonTools::remove_bool(pan_invariant, theJson, "pan_invariant");
    JsonTools::remove_double(placement_margin, theJson, "placement_margin");

    auto json = JsonTools::remove(theJson, "countries");
    if (!json.isNull())
    {
      std::set<std::string> codes;
      JsonTools::extract_set("countries", codes, json);
      for (const auto& code : codes)
        countries.insert(Fmi::ascii_tolower_copy(code));
    }

    json = JsonTools::remove(theJson, "features");
    if (!json.isNull())
      JsonTools::extract_set("features", features, json);

    JsonTools::remove_string(symbol, theJson, "symbol");

    json = JsonTools::remove(theJson, "symbols");
    if (!json.isNull())
    {
      if (json.isArray())
      {
        // Just a default selection is given
        std::vector<AttributeSelection> selection;
        JsonTools::extract_array("symbols", selection, json, theConfig);
        symbols["default"] = selection;
      }
      else if (json.isObject())
      {
        const auto features = json.getMemberNames();
        for (const auto& feature : features)
        {
          Json::Value& innerjson = json[feature];
          if (!innerjson.isArray())
            throw Fmi::Exception(
                BCP,
                "LocationLayer symbols setting does not contain a hash of JSON arrays for each "
                "feature");
          std::vector<AttributeSelection> selection;
          JsonTools::extract_array("symbols", selection, innerjson, theConfig);
          symbols[feature] = selection;
        }
      }
      else
        throw Fmi::Exception(BCP, "LocationLayer symbols setting must be an array or a JSON hash");
    }

    // Parse optional label placement config
    auto label_json = JsonTools::remove(theJson, "label");
    if (!label_json.isNull())
      label_config = parseLabelConfig(label_json, theConfig);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ======================================================================
// LocationLayer::generate
// ======================================================================

void LocationLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // Time execution
    std::string report = "LocationLayer::generate finished in %t sec CPU, %w sec real\n";
    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);

    // A keyword must be defined
    if (keyword.empty())
      throw Fmi::Exception(BCP, "No keyword specified for location-layer");

    // A symbol must be defined either globally or for values
    if (!symbol && symbols.empty())
      throw Fmi::Exception(
          BCP,
          "Must define default symbol with 'symbol' or several 'symbols' for specific values in a "
          "location-layer");

    // Establish the data
    auto q = getModel(theState);

    // Get projection details
    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // Create the coordinate transformation from geonames coordinates to image coordinates
    Fmi::CoordinateTransformation transformation("WGS84", crs);

    // Update the globals
    addCss(theGlobals, theState);

    // Read the data from geonames. We use autocomplete mode to get a good
    // prioritized sort for the locations.
    const auto& engine = theState.getGeoEngine();
    Locus::QueryOptions options;
    auto locations = engine.keywordSearch(options, keyword);
    engine.sort(locations);

    if (locations.empty())
      throw Fmi::Exception(BCP, "No locations found for keyword '" + keyword + "'");

    // Clip if necessary
    addClipRect(theLayersCdt, theGlobals, box, theState);

    // ----------------------------------------------------------------
    // PASS 1: filter by mindistance, collect accepted locations and
    //         their pixel coordinates.  This decouples the NearTree
    //         filtering from symbol/label emission so label placement
    //         can see the full set before any SVG is written.
    //
    // pan_invariant mode:
    //   The strict-bbox filter is replaced with a *margin-extended*
    //   bbox.  Cities whose anchors lie outside the visible bbox but
    //   inside the buffered region still participate in placement so
    //   that visible cities see the same neighbours regardless of how
    //   the request bbox is shifted (panning).  At render time we
    //   skip elements whose anchor is outside the original bbox.
    //   For large keyword sets (e.g. 200k world locations) we add a
    //   WGS84 prefilter so we don't pay for projecting points that
    //   are obviously outside the buffered region.
    // ----------------------------------------------------------------

    // Buffered image bbox (in image pixel coords).  When pan_invariant
    // is off, margin = 0 and this collapses to the existing strict bbox.
    double margin = 0.0;
    if (pan_invariant)
      margin = (placement_margin ? *placement_margin : auto_margin(mindistance, label_config));
    const double bx1 = -margin;
    const double by1 = -margin;
    const double bx2 = static_cast<double>(box.width()) + margin;
    const double by2 = static_cast<double>(box.height()) + margin;

    // WGS84 prefilter: a cheap lon/lat box check can drop most of a
    // 200k-entry keyword list before we pay for the full projection.
    // Disabled when pan_invariant is off (the existing strict-bbox
    // filter happens after projection like before).
    LonLatPrefilter prefilter;
    if (pan_invariant)
      prefilter = wgs84_prefilter(crs, box, bx1, by1, bx2, by2);

    std::vector<AcceptedLocation> accepted = accept_locations(
        locations, prefilter, transformation, box, bx1, by1, bx2, by2, mindistance, countries, features);

    // ----------------------------------------------------------------
    // PASS 2 (optional): run label placement on the accepted set.
    // Text dimensions are measured here so that the pure placement
    // algorithms in LabelPlacement.cpp have no TextUtility dependency.
    // ----------------------------------------------------------------

    std::vector<PlacedLabel> placed_labels;

    if (!label_config.empty())
      placed_labels = place_labels(accepted, label_config, crs, box, theState);

    // ----------------------------------------------------------------
    // PASS 3: emit SVG.
    //
    // Render order within the group:
    //   1) labels (halo first, then fill)
    //   2) markers
    // Drawing markers last keeps them visually clean even when the label
    // halo would otherwise bleed onto them — useful when offset is small.
    //
    // Across layers in the product, weather data should sit above the
    // location layer (higher z-order in the product JSON).
    // ----------------------------------------------------------------

    // Open the <g> wrapper as a stand-alone layer (no nested tags).  All
    // labels and markers are pushed afterwards as top-level siblings so
    // the render order is exactly the push order.  The </g> close is
    // concatenated onto the last layer pushed — the group_cdt itself if
    // nothing follows, otherwise the last marker (or last label, if no
    // markers were emitted).
    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "";

    // Add layer attributes to the group, not to the individual elements
    theState.addAttributes(theGlobals, group_cdt, attributes);

    theLayersCdt.PushBack(group_cdt);

    // Emit labels first (so markers can render on top of them).
    // Iterate in reverse input order: input order is geonames priority
    // (highest first), so reversing means highest-priority text renders
    // last and stays visually on top when labels overlap.  Mostly only
    // matters for the `fixed` algorithm (no conflict detection); the
    // others avoid overlap by construction but the reverse order is a
    // safe default.
    // In pan_invariant mode the algorithm also ran on candidates whose
    // anchors fell into the buffered margin but outside the displayed
    // bbox.  Those anchor positions are at i where !inside(box, anchor)
    // and we skip emitting both their labels and their markers — they
    // existed only to influence the placement decisions of visible
    // neighbours.  When pan_invariant is off, the candidate set was
    // already pre-filtered to the visible bbox so this check is a
    // cheap no-op.
    auto anchorVisible = [&](size_t i) -> bool {
      if (!pan_invariant)
        return true;
      return inside(box, accepted[i].x, accepted[i].y);
    };

    emit_labels(theLayersCdt, placed_labels, accepted, label_config, anchorVisible);

    // Then emit markers.  They MUST go through layer.tags (not as
    // top-level layer entries) because the SVG template hard-codes a `>`
    // after layer attributes, which would mangle self-closing `<use ... />`
    // into `<use ...>\n/>`.  A single collector-layer with empty start
    // and end carries all <use> elements as nested tags so each renders
    // as one self-contained `<use attrs/>`.
    //
    // Iterated in reverse input order for the same reason as labels:
    // if two markers happen to land on top of each other (e.g. tiny
    // mindistance), the highest-priority one stays visible.
    // When label placement is active, suppress markers whose label was
    // dropped — an isolated marker on the map confuses the reader because
    // they cannot identify what location it points to.
    CTPP::CDT marker_cdt(CTPP::CDT::HASH_VAL);
    marker_cdt["start"] = "";
    marker_cdt["end"] = "";
    bool any_marker = false;

    const bool labels_active = !label_config.empty();
    for (size_t i = accepted.size(); i-- > 0;)
    {
      Fmi::check_cancelled();

      // No label means no marker.  Two cases:
      //   (a) i is past placed_labels.size() because max_labels truncated
      //       the candidate set — this candidate was never processed
      //   (b) i is in range but the algorithm could not place its label
      // Without a label, an isolated marker is unreadable.
      if (labels_active && (i >= placed_labels.size() || !placed_labels[i].placed))
        continue;
      if (!anchorVisible(i))
        continue;

      if (add_marker(marker_cdt, theGlobals, theState, accepted[i], symbol, symbols))
        any_marker = true;
    }

    if (any_marker)
      theLayersCdt.PushBack(marker_cdt);

    // Close the <g> wrapper on whichever layer was pushed last.  This is
    // the group_cdt itself if neither labels nor markers were emitted.
    theLayersCdt[theLayersCdt.Size() - 1]["end"].Concat("\n  </g>");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ======================================================================
// LocationLayer::getFeatureInfo
// ======================================================================

void LocationLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ======================================================================
// LocationLayer::hash_value
// ======================================================================

std::size_t LocationLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(keyword));
    Fmi::hash_combine(hash, Fmi::hash_value(mindistance));
    Fmi::hash_combine(hash, Fmi::hash_value(pan_invariant));
    if (placement_margin)
      Fmi::hash_combine(hash, Fmi::hash_value(*placement_margin));
    Fmi::hash_combine(hash, Fmi::hash_value(countries));
    Fmi::hash_combine(hash, Fmi::hash_value(features));
    Fmi::hash_combine(hash, Fmi::hash_value(symbol));
    Fmi::hash_combine(hash, Dali::hash_symbol(symbol, theState));

    for (const auto& name_symbol : symbols)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(name_symbol.first));
      for (const auto& selection : name_symbol.second)
        Fmi::hash_combine(hash, Dali::hash_value(selection, theState));
    }

    Fmi::hash_combine(hash, hashLabelConfig(label_config));

    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
