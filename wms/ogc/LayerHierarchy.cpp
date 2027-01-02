#include "LayerHierarchy.h"
#include "Layer.h"
#include "LayerProxy.h"
#include "NamespacePattern.h"
#include "TimeDimension.h"
#include <boost/algorithm/string.hpp>
#include <boost/make_shared.hpp>
#include <cmath>
#include <cstddef>
#include <memory>
#include <set>
#include <sstream>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
#ifndef WITHOUT_AUTHENTICATION
#include <engines/authentication/Engine.h>
#endif

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
namespace
{

// ----------------------------------------------------------------------
// DEBUGGING
// ----------------------------------------------------------------------

void printHierarchy(const std::string& prefix,
                    unsigned int level,
                    std::ostream& ost,
                    const LayerHierarchy& lh)
{
  ost << prefix << lh.name << "(L#" << level << (lh.sublayers.empty() ? "-Leaf)" : ") ")
      << (lh.geographicBoundingBox ? "1" : "0") << (lh.projectedBoundingBox ? "1" : "0")
      << (lh.timeDimension ? "1" : "0") << (lh.elevationDimension ? "1" : "0") << '\n';
  for (const auto& item : lh.sublayers)
    printHierarchy(prefix + " ", level + 1, ost, *item);
}

// ----------------------------------------------------------------------
// LAYER TREE CONSTRUCTION
// ----------------------------------------------------------------------

void expand_layer(LayerHierarchy& lh)
{
  if (!lh.timeDimension)
    return;
  const auto& td = lh.timeDimension->getLayer()->getTimeDimensions();
  if (!td)
    return;
  const auto& origintimes = td->getOrigintimes();
  if (origintimes.size() <= 1)
    return;
  for (const auto& ot : origintimes)
  {
    lh.sublayers.push_back(boost::make_shared<LayerHierarchy>(lh.name));
    auto& rt = *lh.sublayers.back();
    rt.parent = &lh;
    rt.baseInfoLayer = lh.baseInfoLayer;
    rt.geographicBoundingBox = lh.geographicBoundingBox;
    rt.projectedBoundingBox = lh.projectedBoundingBox;
    rt.elevationDimension = lh.elevationDimension;
    rt.timeDimension = lh.timeDimension;
    rt.reference_time = ot;
  }
}

void add_sublayers(LayerHierarchy& lh,
                   const std::map<std::string, const LayerProxy*>& named_layers,
                   const std::set<std::string>& real_layers,
                   std::set<std::string>& processed_layers,
                   LayerHierarchy::HierarchyType hierarchy_type)
{
  if (!lh.reference_time)
  {
    std::string pfx = lh.name + ":";
    for (auto pos = named_layers.lower_bound(pfx); pos != named_layers.end(); ++pos)
    {
      if (!boost::algorithm::starts_with(pos->first, pfx))
        break;
      if (processed_layers.count(pos->first))
        continue;
      processed_layers.insert(pos->first);
      lh.sublayers.push_back(boost::make_shared<LayerHierarchy>(pos->first));
      lh.sublayers.back()->parent = &lh;
      add_sublayers(
          *lh.sublayers.back(), named_layers, real_layers, processed_layers, hierarchy_type);
    }
  }
  if (!lh.sublayers.empty() && real_layers.count(lh.name) != 0)
  {
    // A layer of its own besides being the prefix of its sublayers
    processed_layers.insert(lh.name);
    const LayerProxy& p = *named_layers.at(lh.name);
    lh.named_container = true;
    lh.baseInfoLayer = p;
    lh.geographicBoundingBox = p;
    lh.projectedBoundingBox = p;
    lh.timeDimension = p;
    lh.elevationDimension = p;
  }
  else if (lh.sublayers.empty())
  {
    processed_layers.insert(lh.name);
    const LayerProxy& p = *named_layers.at(lh.name);
    lh.baseInfoLayer = p;
    lh.geographicBoundingBox = p;
    lh.projectedBoundingBox = p;
    lh.timeDimension = p;
    lh.elevationDimension = p;
    if (hierarchy_type == LayerHierarchy::HierarchyType::recursivetimes)
      expand_layer(lh);
  }
}

// ----------------------------------------------------------------------
// LEAF COLLECTION
// ----------------------------------------------------------------------

std::list<const LayerHierarchy*> get_leaf_layers(const LayerHierarchy& lh)
{
  std::list<const LayerHierarchy*> out;
  if (lh.sublayers.empty())
  {
    out.push_back(&lh);
    return out;
  }
  for (const auto& c : lh.sublayers)
  {
    auto sub = get_leaf_layers(*c);
    out.insert(out.end(), sub.begin(), sub.end());
  }
  return out;
}

// ----------------------------------------------------------------------
// LAYER ATTRIBUTE KEYS
//
// Each "key" is a canonical string representation of one layer attribute
// (geo bbox, time dim, elev dim, projected bbox).  Equal strings mean
// equal values.  We use these strings in the "already declared" search
// tree (InheritedState) to decide whether to suppress output.
// ----------------------------------------------------------------------


std::string geo_key(const LayerHierarchy& lh)
{
  if (!lh.geographicBoundingBox)
    return "";
  auto info = lh.geographicBoundingBox->getLayer()->getGeographicBoundingBoxInfo(true);
  if (!info || !info->Exists("ex_geographic_bounding_box"))
    return "";
  auto& bb = (*info)["ex_geographic_bounding_box"];
  auto r = [](double v) { return std::round(v * 1e9) / 1e9; };
  return std::to_string(r(bb["west_bound_longitude"].GetFloat())) + "," +
         std::to_string(r(bb["east_bound_longitude"].GetFloat())) + "," +
         std::to_string(r(bb["south_bound_latitude"].GetFloat())) + "," +
         std::to_string(r(bb["north_bound_latitude"].GetFloat()));
}

std::string time_key(const LayerHierarchy& lh)
{
  if (!lh.timeDimension)
    return "";
  // An origintime sublayer has the times of its own origintime only
  auto info = lh.timeDimension->getLayer()->getTimeDimensionInfo(false, {}, {}, lh.reference_time, true);
  if (!info || !info->Exists("time_dimension"))
    return "";
  // Use the raw CDT dump as a stable key
  return (*info)["time_dimension"].RecursiveDump();
}

// The interval dimension has no hierarchy node of its own: it lives on the
// time dimension's layer. It is keyed and suppressed independently of the
// time dimension, so siblings that share a time period but offer different
// intervals each declare their own.
std::string interval_key(const LayerHierarchy& lh)
{
  if (!lh.timeDimension)
    return "";
  auto info = lh.timeDimension->getLayer()->getIntervalDimensionInfo(true);
  if (!info || !info->Exists("interval_dimension"))
    return "";
  return (*info)["interval_dimension"].RecursiveDump();
}

std::string elev_key(const LayerHierarchy& lh)
{
  if (!lh.elevationDimension)
    return "";
  auto info = lh.elevationDimension->getLayer()->getElevationDimensionInfo(true);
  if (!info || !info->Exists("elevation_dimension"))
    return "";
  return (*info)["elevation_dimension"].RecursiveDump();
}

// For projected bbox, produce a map crs_id -> "minx,miny,maxx,maxy"
// so we can suppress individual CRS entries already declared above.
using ProjMap = std::map<std::string, std::string>;

ProjMap proj_map(const LayerHierarchy& lh)
{
  ProjMap out;
  if (!lh.projectedBoundingBox)
    return out;
  auto info = lh.projectedBoundingBox->getLayer()->getProjectedBoundingBoxInfo(true);
  if (!info)
    return out;

  auto r = [](double v) { return std::round(v * 1e9) / 1e9; };

  // CRS entries without bbox (AUTO2 etc.)
  if (info->Exists("crs"))
  {
    auto& arr = (*info)["crs"];
    for (std::size_t i = 0; i < arr.Size(); ++i)
      out[arr[i].GetString()] = "__present__";
  }
  // Override with actual bbox values
  if (info->Exists("bounding_box"))
  {
    auto& arr = (*info)["bounding_box"];
    for (std::size_t i = 0; i < arr.Size(); ++i)
    {
      auto& bb = arr[i];
      if (!bb.Exists("crs"))
        continue;
      std::string crs = bb["crs"].GetString();
      out[crs] = std::to_string(r(bb["minx"].GetFloat())) + "," +
                 std::to_string(r(bb["miny"].GetFloat())) + "," +
                 std::to_string(r(bb["maxx"].GetFloat())) + "," +
                 std::to_string(r(bb["maxy"].GetFloat()));
    }
  }
  return out;
}

// ----------------------------------------------------------------------
// GROUPING ALGORITHM
//
// For a set of direct children (leaf or sub-namespace), we group them
// by shared attributes in priority order:
//   1. geographic bbox
//   2. time dimension
//   3. elevation dimension
//   4. projected bbox (per CRS)
//
// Each group shares those attributes and can declare them once at the
// group's virtual parent level.  Within a group, further splits happen
// on the remaining attributes.
//
// Implementation: we don't actually create new hierarchy nodes.
// Instead, during output generation we collect the "group header"
// (shared attributes) and emit it once before the group's children.
// We pass it down as InheritedState so children suppress matching
// entries.
// ----------------------------------------------------------------------

// InheritedState: what has already been declared by ancestors.
// Keyed by canonical strings so lookup is O(log n).
struct InheritedState
{
  std::string geoKey;           // empty = not yet declared
  std::string timeKey;          // empty = not yet declared
  std::string intervalKey;      // empty = not yet declared
  std::string elevKey;          // empty = not yet declared
  ProjMap projDeclared;         // crs_id -> bbox_key already declared
  SharedLayer timeDimLayer;  // for actual template output
  SharedLayer elevDimLayer;  // for actual template output
};

// ----------------------------------------------------------------------
// GROUP DESCRIPTOR
//
// Describes a set of sibling layers that share the same geo/time/elev
// values and for which we emit a virtual group node declaring those
// shared values once.
// ----------------------------------------------------------------------

struct LayerGroup
{
  std::string geoKey;
  std::string timeKey;
  std::string intervalKey;
  std::string elevKey;
  // The representative layer for each shared attribute
  const LayerHierarchy* geoSource = nullptr;
  const LayerHierarchy* timeSource = nullptr;
  const LayerHierarchy* intervalSource = nullptr;
  const LayerHierarchy* elevSource = nullptr;
  // Per-CRS entries shared by all members
  ProjMap sharedProj;
  // Members of this group
  std::vector<const LayerHierarchy*> members;
};

// The key if all the leaves share it, otherwise an empty string. A leaf without the
// attribute (an empty key) breaks the unanimity too, since it would otherwise inherit
// the value from the group. The representative is the first leaf, or nullptr.
std::string unanimous_key(const std::list<const LayerHierarchy*>& leaves,
                          std::string (*key_function)(const LayerHierarchy&),
                          const LayerHierarchy*& repr)
{
  repr = nullptr;
  if (leaves.empty())
    return "";
  std::string k = key_function(*leaves.front());
  if (k.empty())
    return "";
  for (const auto* leaf : leaves)
    if (key_function(*leaf) != k)
      return "";
  repr = leaves.front();
  return k;
}

// The most common key across the leaves. The representative is the first leaf with
// that key if the key is not empty. A leaf without the attribute (an empty key) gives an
// empty key: it would otherwise inherit a dimension it does not have from the group. Leaves
// with another value declare their own, which replaces the inherited one.
std::string most_common_key(const std::list<const LayerHierarchy*>& leaves,
                            std::string (*key_function)(const LayerHierarchy&),
                            const LayerHierarchy*& repr)
{
  std::map<std::string, int> counts;
  std::map<std::string, const LayerHierarchy*> first;
  for (const auto* leaf : leaves)
  {
    std::string k = key_function(*leaf);
    if (k.empty())
    {
      repr = nullptr;
      return "";
    }
    counts[k]++;
    if (!k.empty() && !first.count(k))
      first[k] = leaf;
  }
  std::string child_key;
  int best = 0;
  for (const auto& [k, v] : counts)
    if (v > best)
    {
      best = v;
      child_key = k;
    }
  if (!child_key.empty())
  {
    auto it = first.find(child_key);
    if (it != first.end())
      repr = it->second;
  }
  return child_key;
}

// Remove the entries which do not have an identical value in the other map
void retain_common_entries(ProjMap& pm, const ProjMap& other)
{
  std::vector<std::string> remove;
  for (const auto& [crs, val] : pm)
  {
    auto it = other.find(crs);
    if (it == other.end() || it->second != val)
      remove.push_back(crs);
  }
  for (const auto& c : remove)
    pm.erase(c);
}

// The projected bbox entries shared by all leaves of the layer
ProjMap unanimous_proj_map(const LayerHierarchy& member)
{
  ProjMap member_pm;
  auto leaves = get_leaf_layers(member);
  bool pm_first = true;
  for (const auto* leaf : leaves)
  {
    ProjMap leaf_pm = proj_map(*leaf);
    if (pm_first)
    {
      member_pm = leaf_pm;
      pm_first = false;
    }
    else
      retain_common_entries(member_pm, leaf_pm);
  }
  return member_pm;
}

// Group a flat list of child nodes by geo+time+elev, then find the
// projected bbox entries common to ALL members of each group.
std::vector<LayerGroup> group_children(
    const std::list<boost::shared_ptr<LayerHierarchy>>& sublayers)
{
  // Collect (geo,time,elev) tuples
  std::map<std::tuple<std::string, std::string, std::string>, LayerGroup> groups;

  for (const auto& child : sublayers)
  {
    // For intermediate children, aggregate keys across all their leaves
    // by using the most common value (for time/elev) or unanimous value
    // (for geo/proj).
    auto leaves = get_leaf_layers(*child);

    // Representative leaves for each dimension. We must pick a leaf rather
    // than the intermediate `child`, because the per-dimension emit_*()
    // helpers bail when the node has no dimension set. If `*Source` ever
    // pointed at an intermediate, emit_*() would silently produce nothing
    // while emit_group() still poisoned child_inh.*Key, which suppressed
    // the dimension throughout the subtree.
    const LayerHierarchy* geo_repr = nullptr;
    const LayerHierarchy* time_repr = nullptr;
    const LayerHierarchy* interval_repr = nullptr;
    const LayerHierarchy* elev_repr = nullptr;

    // geo: unanimous only
    std::string child_geo = unanimous_key(leaves, geo_key, geo_repr);

    // time: most common across leaves
    std::string child_time = most_common_key(leaves, time_key, time_repr);

    // elev: most common across leaves
    std::string child_elev = most_common_key(leaves, elev_key, elev_repr);

    // interval: unanimous only. Not part of the group key — group members may
    // share geo/time/elev yet differ in intervals, and then each declares its
    // own. Unlike the other dimensions the interval dimension is optional, and
    // a layer without one must not inherit it from the group.
    std::string child_interval = unanimous_key(leaves, interval_key, interval_repr);

    auto key = std::make_tuple(child_geo, child_time, child_elev);
    auto& grp = groups[key];
    grp.geoKey = child_geo;
    grp.timeKey = child_time;
    grp.elevKey = child_elev;
    if (geo_repr && !grp.geoSource)
      grp.geoSource = geo_repr;
    if (time_repr && !grp.timeSource)
      grp.timeSource = time_repr;
    if (elev_repr && !grp.elevSource)
      grp.elevSource = elev_repr;
    // Interval is not in the group key, so the group declares it only if all
    // members share it. A member with different or no intervals disables it
    // for the rest of the group.
    if (grp.members.empty())
    {
      grp.intervalSource = interval_repr;
      grp.intervalKey = child_interval;
    }
    else if (child_interval != grp.intervalKey)
    {
      grp.intervalSource = nullptr;
      grp.intervalKey.clear();
    }
    grp.members.push_back(child.get());
  }

  // For each group, find projected bbox entries unanimous across all members
  std::vector<LayerGroup> result;
  for (auto& [key, grp] : groups)
  {
    // Seed shared proj from first member
    bool first = true;
    for (const auto* member : grp.members)
    {
      // Collect the unanimous proj map for this member's subtree
      ProjMap member_pm = unanimous_proj_map(*member);

      if (first)
      {
        grp.sharedProj = member_pm;
        first = false;
      }
      else
        retain_common_entries(grp.sharedProj, member_pm);
    }
    result.push_back(std::move(grp));
  }
  return result;
}

// ----------------------------------------------------------------------
// GETCAPABILITIES OUTPUT — forward declaration
// ----------------------------------------------------------------------

void add_layer_info(bool multiple_intervals,
                    Fmi::CDT& layerData,
                    const LayerHierarchy& lh,
                    const std::string& language,
                    const std::string& defaultLanguage,
                    const std::optional<Fmi::DateTime>& starttime,
                    const std::optional<Fmi::DateTime>& endtime,
                    const std::optional<Fmi::DateTime>& reference_time,
                    const InheritedState& inh);

// Emit geo bbox CDT if not already declared
void emit_geo(Fmi::CDT& capa, const LayerHierarchy& src, const InheritedState& inh)
{
  std::string k = geo_key(src);
  if (k.empty() || k == inh.geoKey)
    return;
  auto info = src.geographicBoundingBox->getLayer()->getGeographicBoundingBoxInfo(true);
  if (info)
    capa.MergeCDT(*info);
}

// Emit time dimension CDT if not already declared
void emit_time(Fmi::CDT& capa,
               const LayerHierarchy& src,
               bool multiple_intervals,
               const std::optional<Fmi::DateTime>& starttime,
               const std::optional<Fmi::DateTime>& endtime,
               const std::optional<Fmi::DateTime>& reference_time,
               bool sublayer_is_reference_time_layer,
               const InheritedState& inh)
{
  if (!src.timeDimension)
    return;
  std::string k = time_key(src);
  if (!k.empty() && k == inh.timeKey)
    return;

  auto wmslayer = src.timeDimension->getLayer();
  std::optional<Fmi::CDT> time_dim;
  if (sublayer_is_reference_time_layer)
    time_dim = wmslayer->getReferenceDimensionInfo(true);
  else if (src.reference_time)
    time_dim =
        wmslayer->getTimeDimensionInfo(multiple_intervals, starttime, endtime, *src.reference_time, true);
  else
    time_dim =
        wmslayer->getTimeDimensionInfo(multiple_intervals, starttime, endtime, reference_time, true);

  if (time_dim)
    capa.MergeCDT(*time_dim);
}

// Emit interval dimension CDT if not already declared. Tracked separately
// from the time dimension (see interval_key): a layer that shares its time
// period with siblings must still declare its own intervals instead of
// silently inheriting a neighbour's.
void emit_interval(Fmi::CDT& capa, const LayerHierarchy& src, const InheritedState& inh)
{
  if (!src.timeDimension)
    return;
  std::string k = interval_key(src);
  if (k.empty() || k == inh.intervalKey)
    return;
  auto info = src.timeDimension->getLayer()->getIntervalDimensionInfo(true);
  if (info)
    capa.MergeCDT(*info);
}

// Emit elevation dimension CDT if not already declared
void emit_elev(Fmi::CDT& capa, const LayerHierarchy& src, const InheritedState& inh)
{
  if (!src.elevationDimension)
    return;
  std::string k = elev_key(src);
  if (!k.empty() && k == inh.elevKey)
    return;
  auto info = src.elevationDimension->getLayer()->getElevationDimensionInfo(true);
  if (info)
    capa.MergeCDT(*info);
}

// Emit projected bbox delta (only CRS entries not already in inh.projDeclared)
void emit_proj_delta(Fmi::CDT& capa, const ProjMap& pm, const InheritedState& inh)
{
  if (pm.empty())
    return;

  Fmi::CDT delta_crs(Fmi::CDT::ARRAY_VAL);
  Fmi::CDT delta_bbox(Fmi::CDT::ARRAY_VAL);

  for (const auto& [crs_id, val] : pm)
  {
    auto it = inh.projDeclared.find(crs_id);
    if (it != inh.projDeclared.end() && it->second == val)
      continue;

    delta_crs.PushBack(crs_id);
    if (val != "__present__")
    {
      // Parse "minx,miny,maxx,maxy"
      std::vector<double> nums;
      std::istringstream ss(val);
      std::string tok;
      while (std::getline(ss, tok, ','))
        nums.push_back(std::stod(tok));
      if (nums.size() == 4)
      {
        Fmi::CDT bb(Fmi::CDT::HASH_VAL);
        bb["crs"] = crs_id;
        bb["minx"] = nums[0];
        bb["miny"] = nums[1];
        bb["maxx"] = nums[2];
        bb["maxy"] = nums[3];
        delta_bbox.PushBack(bb);
      }
    }
  }

  if (delta_crs.Size() > 0)
  {
    Fmi::CDT p(Fmi::CDT::HASH_VAL);
    p["crs"] = delta_crs;
    if (delta_bbox.Size() > 0)
      p["bounding_box"] = delta_bbox;
    capa.MergeCDT(p);
  }
}

// Emit the attributes shared by the group members into the virtual node, and record them
// in the inherited state of the children
void emit_shared_attributes(Fmi::CDT& virtual_node,
                            InheritedState& child_inh,
                            const LayerGroup& grp,
                            bool multiple_intervals,
                            const std::optional<Fmi::DateTime>& starttime,
                            const std::optional<Fmi::DateTime>& endtime,
                            const std::optional<Fmi::DateTime>& reference_time,
                            const InheritedState& inh)
{
  // Emit shared attributes into virtual_node. Only update child_inh after
  // confirming the emit actually produced content — otherwise the children
  // would inherit a key the virtual node never declared and suppress their
  // own emission, dropping the dimension from the whole subtree.
  if (grp.geoSource && !grp.geoKey.empty() && grp.geoKey != inh.geoKey)
  {
    emit_geo(virtual_node, *grp.geoSource, inh);
    if (virtual_node.Exists("ex_geographic_bounding_box"))
      child_inh.geoKey = grp.geoKey;
  }
  if (grp.timeSource && !grp.timeKey.empty() && grp.timeKey != inh.timeKey)
  {
    bool ref_time_children = false;  // virtual nodes never have reference_time sublayers directly
    emit_time(virtual_node,
              *grp.timeSource,
              multiple_intervals,
              starttime,
              endtime,
              reference_time,
              ref_time_children,
              inh);
    if (virtual_node.Exists("time_dimension"))
    {
      child_inh.timeKey = grp.timeKey;
      child_inh.timeDimLayer =
          grp.timeSource->timeDimension ? grp.timeSource->timeDimension->getLayer() : nullptr;
    }
  }
  if (grp.intervalSource && !grp.intervalKey.empty() && grp.intervalKey != inh.intervalKey)
  {
    emit_interval(virtual_node, *grp.intervalSource, inh);
    if (virtual_node.Exists("interval_dimension"))
      child_inh.intervalKey = grp.intervalKey;
  }
  if (grp.elevSource && !grp.elevKey.empty() && grp.elevKey != inh.elevKey)
  {
    emit_elev(virtual_node, *grp.elevSource, inh);
    if (virtual_node.Exists("elevation_dimension"))
    {
      child_inh.elevKey = grp.elevKey;
      child_inh.elevDimLayer = grp.elevSource->elevationDimension
                                   ? grp.elevSource->elevationDimension->getLayer()
                                   : nullptr;
    }
  }
  if (!grp.sharedProj.empty())
  {
    emit_proj_delta(virtual_node, grp.sharedProj, inh);
    for (const auto& [crs, val] : grp.sharedProj)
      child_inh.projDeclared[crs] = val;
  }
}

// ----------------------------------------------------------------------
// VIRTUAL GROUP NODE OUTPUT
//
// When a group has >1 member and shares geo/time/elev/proj attributes,
// we emit those shared attributes into an anonymous (title-only)
// intermediate layer and recurse with an updated InheritedState.
// If a group has exactly 1 member, no virtual node is needed.
// ----------------------------------------------------------------------

void emit_group(bool multiple_intervals,
                Fmi::CDT& layerData,
                const LayerGroup& grp,
                const std::string& language,
                const std::string& defaultLanguage,
                const std::optional<Fmi::DateTime>& starttime,
                const std::optional<Fmi::DateTime>& endtime,
                const std::optional<Fmi::DateTime>& reference_time,
                const InheritedState& inh)
{
  // Build the child inherited state for members of this group
  InheritedState child_inh = inh;

  bool need_virtual_node =
      (grp.members.size() > 1) && (!grp.geoKey.empty() || !grp.timeKey.empty() ||
                                   !grp.elevKey.empty() || !grp.sharedProj.empty());

  Fmi::CDT* target = &layerData;  // where to push children
  Fmi::CDT virtual_node(Fmi::CDT::HASH_VAL);

  if (need_virtual_node)
  {
    emit_shared_attributes(virtual_node,
                           child_inh,
                           grp,
                           multiple_intervals,
                           starttime,
                           endtime,
                           reference_time,
                           inh);

    bool has_content = virtual_node.Exists("ex_geographic_bounding_box") ||
                       virtual_node.Exists("time_dimension") ||
                       virtual_node.Exists("interval_dimension") ||
                       virtual_node.Exists("elevation_dimension") || virtual_node.Exists("crs");

    if (has_content)
    {
      // Use title of first member's common prefix as the group title
      // (just the namespace prefix — don't add a queryable layer name)
      virtual_node["title"] = grp.members.front()->name;
      virtual_node["queryable"] = 0;
      virtual_node["sublayers"] = Fmi::CDT(Fmi::CDT::ARRAY_VAL);
      layerData.PushBack(virtual_node);
      // Children go into the virtual node's sublayers
      target = &(layerData[layerData.Size() - 1]["sublayers"]);
    }
  }

  // Recurse into members
  for (const auto* member : grp.members)
    add_layer_info(multiple_intervals,
                   *target,
                   *member,
                   language,
                   defaultLanguage,
                   starttime,
                   endtime,
                   reference_time,
                   child_inh);
}

// Base info and styles of a leaf layer
void base_info(Fmi::CDT& capa,
               const LayerHierarchy& lh,
               const std::string& language,
               const std::string& defaultLanguage)
{
  auto baseInfo = lh.baseInfoLayer->getLayer()->getLayerBaseInfo(language, defaultLanguage, true);
  if (baseInfo)
  {
    if (lh.reference_time)
    {
      std::string rt = lh.reference_time->to_iso_string();
      (*baseInfo)["name"] = (*baseInfo)["name"].GetString() + ":origintime_" + rt;
      (*baseInfo)["title"] = (*baseInfo)["title"].GetString() + " origintime " + rt;
    }
    capa = *baseInfo;
    auto styles = lh.baseInfoLayer->getLayer()->getStyleInfo(language, defaultLanguage, true);
    if (styles)
      capa.MergeCDT(*styles);
  }
}

// The inherited state of the children of a layer after emitting its attributes
InheritedState children_inherited_state(const LayerHierarchy& lh, const InheritedState& inh)
{
  InheritedState child_inh = inh;
  if (lh.geographicBoundingBox)
  {
    std::string k = geo_key(lh);
    if (!k.empty() && k != inh.geoKey)
      child_inh.geoKey = k;
  }
  if (lh.timeDimension)
  {
    std::string k = time_key(lh);
    if (!k.empty() && k != inh.timeKey)
    {
      child_inh.timeKey = k;
      child_inh.timeDimLayer = lh.timeDimension->getLayer();
    }
    std::string ik = interval_key(lh);
    if (!ik.empty() && ik != inh.intervalKey)
      child_inh.intervalKey = ik;
  }
  if (lh.elevationDimension)
  {
    std::string k = elev_key(lh);
    if (!k.empty() && k != inh.elevKey)
    {
      child_inh.elevKey = k;
      child_inh.elevDimLayer = lh.elevationDimension->getLayer();
    }
  }
  if (lh.projectedBoundingBox)
  {
    ProjMap pm = proj_map(lh);
    for (const auto& [crs, val] : pm)
      child_inh.projDeclared[crs] = val;
  }
  return child_inh;
}

// ----------------------------------------------------------------------
// MAIN OUTPUT FUNCTION
// ----------------------------------------------------------------------

void add_layer_info(bool multiple_intervals,
                    Fmi::CDT& layerData,
                    const LayerHierarchy& lh,
                    const std::string& language,
                    const std::string& defaultLanguage,
                    const std::optional<Fmi::DateTime>& starttime,
                    const std::optional<Fmi::DateTime>& endtime,
                    const std::optional<Fmi::DateTime>& reference_time,
                    const InheritedState& inh)
{
  Fmi::CDT capa(Fmi::CDT::HASH_VAL);

  bool sublayer_is_reference_time_layer =
      (!lh.sublayers.empty() && lh.sublayers.back()->reference_time);

  // ---- base info ----
  if ((lh.sublayers.empty() || lh.named_container) && lh.baseInfoLayer)
    base_info(capa, lh, language, defaultLanguage);
  else
  {
    capa["title"] = lh.name;
    capa["queryable"] = 0;
  }

  // ---- geographic bounding box ----
  if (lh.geographicBoundingBox)
    emit_geo(capa, lh, inh);

  // ---- time dimension ----
  if (lh.timeDimension)
    emit_time(capa,
              lh,
              multiple_intervals,
              starttime,
              endtime,
              reference_time,
              sublayer_is_reference_time_layer,
              inh);

  // ---- interval dimension (rides on the time dim layer, tracked apart) ----
  if (lh.timeDimension)
    emit_interval(capa, lh, inh);

  // ---- elevation dimension ----
  if (lh.elevationDimension)
    emit_elev(capa, lh, inh);

  // ---- ensemble member dimension (declared by each leaf, never shared) ----
  if ((lh.sublayers.empty() || lh.named_container) && lh.baseInfoLayer)
  {
    auto info = lh.baseInfoLayer->getLayer()->getMemberDimensionInfo(true);
    if (info)
      capa.MergeCDT(*info);
  }

  // ---- projected bbox ----
  if (lh.projectedBoundingBox)
  {
    ProjMap pm = proj_map(lh);
    emit_proj_delta(capa, pm, inh);
  }

  // ---- recurse ----
  if (lh.sublayers.empty())
  {
    layerData.PushBack(capa);
    return;
  }

  // For intermediate nodes, group direct children and emit groups
  capa["sublayers"] = Fmi::CDT(Fmi::CDT::ARRAY_VAL);
  layerData.PushBack(capa);
  Fmi::CDT& sublayer_target = layerData[layerData.Size() - 1]["sublayers"];

  // Build updated InheritedState for children based on what we just emitted
  const InheritedState child_inh = children_inherited_state(lh, inh);

  // Group children and emit, possibly with virtual group nodes
  auto groups = group_children(lh.sublayers);

  if (groups.size() == 1 && groups[0].members.size() == lh.sublayers.size())
  {
    // All children in one group — emit group's shared attributes as a
    // virtual node only if there is something new to declare
    emit_group(multiple_intervals,
               sublayer_target,
               groups[0],
               language,
               defaultLanguage,
               starttime,
               endtime,
               reference_time,
               child_inh);
  }
  else
  {
    // Multiple groups — emit each group (possibly with virtual nodes)
    for (const auto& grp : groups)
      emit_group(multiple_intervals,
                 sublayer_target,
                 grp,
                 language,
                 defaultLanguage,
                 starttime,
                 endtime,
                 reference_time,
                 child_inh);
  }
}

// Register the layer for all prefixes a:b:... of its name, and the first component as a
// top level layer. A prefix which is also a layer of its own keeps its own proxy.
void register_name_prefixes(const std::string& layer_name,
                            const LayerProxy& proxy,
                            std::map<std::string, const LayerProxy*>& named_layers,
                            std::set<std::string>& real_layers,
                            std::set<std::string>& top_level_layers)
{
  std::vector<std::string> tokens;
  boost::algorithm::split(tokens, layer_name, boost::is_any_of(":"), boost::token_compress_on);
  std::string nm;
  for (const auto& t : tokens)
  {
    if (!nm.empty())
      nm += ":";
    nm += t;
    if (real_layers.count(nm) == 0)
      named_layers[nm] = &proxy;
    if (nm.find(':') == std::string::npos)
      top_level_layers.insert(nm);
  }
  named_layers[nm] = &proxy;  // the layer itself
  real_layers.insert(nm);
}

}  // namespace

// ----------------------------------------------------------------------
// CONSTRUCTORS
// ----------------------------------------------------------------------

LayerHierarchy::LayerHierarchy(std::string n) : name(std::move(n)) {}

#ifndef WITHOUT_AUTHENTICATION
LayerHierarchy::LayerHierarchy(const std::map<std::string, LayerProxy>& layerMap,
                                     const std::optional<std::string>& wms_namespace,
                                     HierarchyType hierarchy_type,
                                     bool reveal_hidden,
                                     const std::optional<std::string>& apikey,
                                     bool auth,
                                     Engine::Authentication::Engine* authEngine)
    : name("__root__"), show_hidden(reveal_hidden), authenticate(auth)
#else
LayerHierarchy::LayerHierarchy(const std::map<std::string, LayerProxy>& layerMap,
                                     const std::optional<std::string>& wms_namespace,
                                     HierarchyType hierarchy_type,
                                     bool reveal_hidden)
    : name("__root__"), show_hidden(reveal_hidden), authenticate(false)
#endif
{
#ifndef WITHOUT_AUTHENTICATION
  processLayers(layerMap, wms_namespace, hierarchy_type, apikey, authEngine);
#else
  processLayers(layerMap, wms_namespace, hierarchy_type);
#endif
}

#ifndef WITHOUT_AUTHENTICATION
void LayerHierarchy::processLayers(const std::map<std::string, LayerProxy>& layerMap,
                                      const std::optional<std::string>& wms_namespace,
                                      HierarchyType hierarchy_type,
                                      const std::optional<std::string>& apikey,
                                      Engine::Authentication::Engine* authEngine)
#else
void LayerHierarchy::processLayers(const std::map<std::string, LayerProxy>& layerMap,
                                      const std::optional<std::string>& wms_namespace,
                                      HierarchyType hierarchy_type)
#endif
{
  std::map<std::string, const LayerProxy*> named_layers;
  std::set<std::string> real_layers;
  std::set<std::string> top_level_layers;

  for (const auto& item : layerMap)
  {
    const auto& layer_name = item.first;
#ifndef WITHOUT_AUTHENTICATION
    const std::string wmsService = "wms";
    if (apikey && authenticate)
      if (authEngine == nullptr || !authEngine->authorize(*apikey, layer_name, wmsService))
        continue;
#endif
    // Hidden layers get past this only with show_hidden, so the info getters are called with
    // show_hidden=true for every layer in the hierarchy
    if (item.second.getLayer()->isHidden() && !show_hidden)
      continue;
    if (wms_namespace && !match_namespace_pattern(layer_name, *wms_namespace))
      continue;

    if (hierarchy_type == HierarchyType::flat)
    {
      auto h = boost::make_shared<LayerHierarchy>(layer_name);
      const LayerProxy& p = item.second;
      h->baseInfoLayer = p;
      h->geographicBoundingBox = p;
      h->projectedBoundingBox = p;
      h->timeDimension = p;
      h->elevationDimension = p;
      sublayers.push_back(h);
    }
    else
      register_name_prefixes(layer_name, item.second, named_layers, real_layers, top_level_layers);
  }

  if (hierarchy_type == HierarchyType::flat)
    return;

  std::set<std::string> processed_layers;
  for (const auto& nm : top_level_layers)
  {
    auto h = boost::make_shared<LayerHierarchy>(nm);
    add_sublayers(*h, named_layers, real_layers, processed_layers, hierarchy_type);
    sublayers.push_back(h);
  }
}

// ----------------------------------------------------------------------
// getCapabilities
// ----------------------------------------------------------------------

Fmi::CDT LayerHierarchy::getCapabilities(
    bool multiple_intervals,
    const std::string& language,
    const std::string& defaultLanguage,
    const std::optional<Fmi::DateTime>& starttime,
    const std::optional<Fmi::DateTime>& endtime,
    const std::optional<Fmi::DateTime>& reference_time) const
{
  Fmi::CDT capa(Fmi::CDT::ARRAY_VAL);
  InheritedState inh;
  add_layer_info(multiple_intervals,
                 capa,
                 *this,
                 language,
                 defaultLanguage,
                 starttime,
                 endtime,
                 reference_time,
                 inh);
  return capa;
}

std::ostream& operator<<(std::ostream& ost, const LayerHierarchy& lh)
{
  printHierarchy("", 1, ost, lh);
  return ost;
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
