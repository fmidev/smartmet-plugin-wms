#include "press/Blocks.h"
#include "JsonTools.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <set>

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
void rejectUnknown(const Json::Value& theJson,
                   const std::set<std::string>& theKnown,
                   const std::string& theContext)
{
  for (const auto& name : theJson.getMemberNames())
    if (theKnown.find(name) == theKnown.end())
      throw Fmi::Exception(BCP, theContext + ": unknown setting '" + name + "'");
}

double numberOf(const Json::Value& theJson, const std::string& theContext)
{
  if (!theJson.isNumeric())
    throw Fmi::Exception(BCP, theContext + " must be a number");
  return theJson.asDouble();
}

bool typeMatches(const std::string& theType, const Json::Value& theValue)
{
  if (theType == "int")
    return theValue.isIntegral();
  if (theType == "number")
    return theValue.isNumeric();
  if (theType == "string")
    return theValue.isString();
  if (theType == "bool")
    return theValue.isBool();
  if (theType == "object")
    return theValue.isObject();
  if (theType == "array")
    return theValue.isArray();
  return false;
}

std::string textOf(const Json::Value& theValue, const std::string& theContext)
{
  if (theValue.isString())
    return theValue.asString();
  if (theValue.isBool())
    return theValue.asBool() ? "true" : "false";
  if (theValue.isIntegral())
    return Fmi::to_string(theValue.asInt64());
  if (theValue.isNumeric())
  {
    std::string s = fmt::format("{}", theValue.asDouble());
    return s;
  }
  throw Fmi::Exception(BCP, theContext + ": an object cannot be used inside a text");
}

bool isNameChar(char c, bool first)
{
  return (c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (!first && c >= '0' && c <= '9'));
}

// "$name" as a whole: the name, else empty
std::string wholeReference(const std::string& s)
{
  if (s.size() < 2 || s[0] != '$')
    return {};
  for (std::size_t i = 1; i < s.size(); i++)
    if (!isNameChar(s[i], i == 1))
      return {};
  return s.substr(1);
}

// The names of the repeat variables in scope ("as" of the enclosing repeat)
using LoopVars = std::set<std::string>;

// "$name" or, for a repeat variable, "$var.member" as a whole: the name with the optional member
// ("var.member"), else empty
std::string wholeReference(const std::string& s, const LoopVars& theLoopVars)
{
  const auto name = wholeReference(s);
  if (!name.empty() || theLoopVars.empty() || s.size() < 4 || s[0] != '$')
    return name;
  const auto dot = s.find('.');
  if (dot == std::string::npos || dot < 2 || dot + 1 >= s.size())
    return {};
  const auto var = s.substr(1, dot - 1);
  const auto member = s.substr(dot + 1);
  if (theLoopVars.find(var) == theLoopVars.end() || wholeReference("$" + var).empty() ||
      wholeReference("$" + member).empty())
    return {};
  return s.substr(1);
}

const Json::Value& parameterValue(const Json::Value& theValues,
                                  const std::string& theParameter,
                                  const std::string& theName)
{
  const auto dot = theParameter.find('.');
  if (dot != std::string::npos)
  {
    // The member of a repeat element
    const auto var = theParameter.substr(0, dot);
    const auto member = theParameter.substr(dot + 1);
    const auto& element = parameterValue(theValues, var, theName);
    if (!element.isObject() || !element.isMember(member))
      throw Fmi::Exception(BCP,
                           "Superblock '" + theName + "': unknown member '" + member + "' of '" +
                               var + "' in '$" + theParameter + "'");
    return element[member];
  }
  if (!theValues.isMember(theParameter))
    throw Fmi::Exception(BCP, "Superblock '" + theName + "': unknown parameter '" + theParameter + "'");
  return theValues[theParameter];
}

Json::Value substituteLayers(const Json::Value& theLayers,
                             const Json::Value& theValues,
                             const std::string& theName,
                             const LoopVars& theLoopVars);

Json::Value substitute(const Json::Value& theJson,
                       const Json::Value& theValues,
                       const std::string& theName,
                       const LoopVars& theLoopVars = {})
{
  if (theJson.isString())
  {
    const std::string s = theJson.asString();
    // "$$..." is the escape of a text that starts with a dollar: one dollar is removed, no more
    if (s.rfind("$$", 0) == 0)
      return Json::Value(s.substr(1));
    const auto name = wholeReference(s, theLoopVars);
    if (!name.empty())
      return parameterValue(theValues, name, theName);

    if (s.find("${") == std::string::npos)
      return theJson;

    std::string out;
    std::size_t pos = 0;
    while (pos < s.size())
    {
      const auto start = s.find("${", pos);
      if (start == std::string::npos)
      {
        out += s.substr(pos);
        break;
      }
      const auto end = s.find('}', start + 2);
      if (end == std::string::npos)
        throw Fmi::Exception(BCP, "Superblock '" + theName + "': unterminated '${' in '" + s + "'");
      out += s.substr(pos, start - pos);
      const auto param = s.substr(start + 2, end - start - 2);
      if (wholeReference("$" + param, theLoopVars).empty())
        throw Fmi::Exception(BCP, "Superblock '" + theName + "': bad parameter name '" + param + "'");
      out += textOf(parameterValue(theValues, param, theName),
                    "Superblock '" + theName + "' parameter '" + param + "'");
      pos = end + 1;
    }
    return Json::Value(out);
  }

  if (theJson.isArray())
  {
    Json::Value out(Json::arrayValue);
    for (const auto& item : theJson)
      out.append(substitute(item, theValues, theName, theLoopVars));
    return out;
  }

  if (theJson.isObject())
  {
    Json::Value out(Json::objectValue);
    for (const auto& key : theJson.getMemberNames())
    {
      // The "layers" arrays are lists of parts: a part may be repeated
      if (key == "layers" && theJson[key].isArray())
        out[key] = substituteLayers(theJson[key], theValues, theName, theLoopVars);
      else
        out[key] = substitute(theJson[key], theValues, theName, theLoopVars);  // never the key
    }
    return out;
  }

  return theJson;
}

// A number or a "$name" of a number parameter (or repeat member)
double repeatStep(const Json::Value& theRepeat,
                  const char* theKey,
                  const Json::Value& theValues,
                  const std::string& theName,
                  const LoopVars& theLoopVars)
{
  if (!theRepeat.isMember(theKey))
    return 0;
  const auto v = substitute(theRepeat[theKey], theValues, theName, theLoopVars);
  if (!v.isNumeric())
    throw Fmi::Exception(BCP,
                         "Superblock '" + theName + "': repeat '" + theKey + "' must be a number");
  return v.asDouble();
}

// Append ".<i>" to every qid of the part and of the arrays nested in its "layers"
void suffixQids(Json::Value& theLayer, const std::string& theSuffix)
{
  if (!theLayer.isObject())
    return;
  if (theLayer.isMember("qid") && theLayer["qid"].isString() && !theLayer["qid"].asString().empty())
    theLayer["qid"] = theLayer["qid"].asString() + "." + theSuffix;
  if (theLayer.isMember("layers") && theLayer["layers"].isArray())
    for (auto& item : theLayer["layers"])
      suffixQids(item, theSuffix);
}

// The offset of a repeat copy: the numeric member "x" or "y" of the element, else the default
double elementOffset(const Json::Value& theElement,
                     const char* theKey,
                     double theDefault,
                     const std::string& theContext)
{
  if (!theElement.isObject() || !theElement.isMember(theKey))
    return theDefault;
  const auto& v = theElement[theKey];
  if (!v.isNumeric())
    throw Fmi::Exception(BCP,
                         theContext + ": the element member '" + theKey + "' must be a number");
  return v.asDouble();
}

// One part with "repeat": the copies for the elements of the array parameter
void repeatPart(const Json::Value& thePart,
                const Json::Value& theValues,
                const std::string& theName,
                const LoopVars& theLoopVars,
                Json::Value& theOut)
{
  const std::string context = "Superblock '" + theName + "': repeat";
  if (!theLoopVars.empty())
    throw Fmi::Exception(BCP, context + " inside a repeat is not supported (repeats do not nest)");

  const auto& repeat = thePart["repeat"];
  if (!repeat.isObject())
    throw Fmi::Exception(BCP, context + " must be an object");
  rejectUnknown(repeat, {"over", "as", "dx", "dy"}, context);

  if (!repeat.isMember("over") || !repeat["over"].isString())
    throw Fmi::Exception(BCP, context + ": 'over' must be a \"$name\" of an array parameter");
  const auto over = wholeReference(repeat["over"].asString());
  if (over.empty())
    throw Fmi::Exception(BCP, context + ": 'over' must be a \"$name\" of an array parameter");
  const auto& array = parameterValue(theValues, over, theName);
  if (!array.isArray())
    throw Fmi::Exception(BCP, context + ": the parameter '" + over + "' is not an array");

  if (!repeat.isMember("as") || !repeat["as"].isString() ||
      wholeReference("$" + repeat["as"].asString()).empty())
    throw Fmi::Exception(BCP, context + ": 'as' must be a name of letters, digits and _");
  const auto var = repeat["as"].asString();
  if (theValues.isMember(var) || theValues.isMember(var + "_index"))
    throw Fmi::Exception(BCP, context + ": 'as' name '" + var + "' is a parameter name");

  const double dx = repeatStep(repeat, "dx", theValues, theName, theLoopVars);
  const double dy = repeatStep(repeat, "dy", theValues, theName, theLoopVars);

  Json::Value part = thePart;
  part.removeMember("repeat");
  const LoopVars vars = {var};

  Json::ArrayIndex i = 0;
  for (const auto& element : array)
  {
    Json::Value values = theValues;
    values[var] = element;
    values[var + "_index"] = static_cast<Json::Int64>(i);

    Json::Value copy = substitute(part, values, theName, vars);
    suffixQids(copy, Fmi::to_string(i));

    // An element may give its own offset from the first copy ("x" and/or "y"), else i*dx, i*dy
    const double x = elementOffset(element, "x", i * dx, context);
    const double y = elementOffset(element, "y", i * dy, context);
    const bool own = element.isObject() && (element.isMember("x") || element.isMember("y"));

    if (dx == 0 && dy == 0 && !own)
      theOut.append(copy);
    else
    {
      // Moved as one unit by the group around the copy
      Json::Value group(Json::objectValue);
      group["layer_type"] = "group";
      group["x"] = x;
      group["y"] = y;
      group["layers"] = Json::Value(Json::arrayValue);
      group["layers"].append(copy);
      theOut.append(group);
    }
    ++i;
  }
}

Json::Value substituteLayers(const Json::Value& theLayers,
                             const Json::Value& theValues,
                             const std::string& theName,
                             const LoopVars& theLoopVars)
{
  Json::Value out(Json::arrayValue);
  for (const auto& part : theLayers)
  {
    if (part.isObject() && part.isMember("repeat"))
      repeatPart(part, theValues, theName, theLoopVars, out);
    else
      out.append(substitute(part, theValues, theName, theLoopVars));
  }
  return out;
}
}  // namespace

// ----------------------------------------------------------------------
// Customer files
// ----------------------------------------------------------------------

void checkBlockName(const std::string& theName, const std::string& theWhat)
{
  if (theName.empty())
    throw Fmi::Exception(BCP, theWhat + " must not be empty");
  if (theName.front() == '/')
    throw Fmi::Exception(BCP, theWhat + " must be relative to the customer directory")
        .addParameter("name", theName);
  std::size_t pos = 0;
  while (pos <= theName.size())
  {
    auto end = theName.find('/', pos);
    if (end == std::string::npos)
      end = theName.size();
    const auto part = theName.substr(pos, end - pos);
    if (part.empty() || part == "." || part == "..")
      throw Fmi::Exception(BCP, theWhat + " must not have empty, '.' or '..' parts")
          .addParameter("name", theName);
    pos = end + 1;
  }
  for (const char c : theName)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.' ||
          c == '/'))
      throw Fmi::Exception(BCP, theWhat + " may contain only letters, digits and _-./")
          .addParameter("name", theName);
}

std::string areaFile(const std::string& theName)
{
  checkBlockName(theName, "Area name");
  return "areas/" + theName + ".json";
}

std::string superBlockFile(const std::string& theName)
{
  checkBlockName(theName, "Superblock definition name");
  return "superblocks/" + theName + ".json";
}

std::string symbolMappingFile(const std::string& theSet)
{
  checkBlockName(theSet, "Symbol set name");
  return "symbols/" + theSet + "/mapping.json";
}

Json::Value readJsonFile(const std::string& thePath)
{
  std::ifstream in(thePath);
  if (!in)
    throw Fmi::Exception(BCP, "File not found or not readable").addParameter("Path", thePath);
  std::stringstream buffer;
  buffer << in.rdbuf();

  Json::CharReaderBuilder builder;
  builder["allowComments"] = true;
  Json::Value json;
  std::string errors;
  const std::string text = buffer.str();
  std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
  if (!reader->parse(text.data(), text.data() + text.size(), &json, &errors))
    throw Fmi::Exception(BCP, "Invalid JSON file")
        .addParameter("Path", thePath)
        .addParameter("Error", errors);
  return json;
}

// ----------------------------------------------------------------------
// Area presets
// ----------------------------------------------------------------------

AreaPreset parseArea(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    const std::string context = "Area '" + theName + "'";
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, context + " must be a JSON object");

    AreaPreset area;
    Json::Value projection;
    if (theJson.isMember("projection"))
    {
      rejectUnknown(theJson, {"projection", "grid", "title"}, context);
      projection = theJson["projection"];
      if (theJson.isMember("grid"))
      {
        const auto& grid = theJson["grid"];
        if (!grid.isObject())
          throw Fmi::Exception(BCP, context + ": 'grid' must be an object");
        rejectUnknown(grid, {"producer", "cell_m"}, context + " grid");
        if (grid.isMember("producer"))
        {
          if (!grid["producer"].isString())
            throw Fmi::Exception(BCP, context + ": grid.producer must be a string");
          area.grid_producer = grid["producer"].asString();
        }
        if (grid.isMember("cell_m"))
        {
          area.grid_cell_m = numberOf(grid["cell_m"], context + ": grid.cell_m");
          if (area.grid_cell_m <= 0)
            throw Fmi::Exception(BCP, context + ": grid.cell_m must be positive");
        }
      }
    }
    else
      projection = theJson;

    if (!projection.isObject() || !projection.isMember("crs"))
      throw Fmi::Exception(BCP, context + ": the projection needs a 'crs'");
    for (const char* key : {"xsize", "ysize"})
      if (projection.isMember(key))
        throw Fmi::Exception(BCP, context + ": the projection must not have '" + key +
                                      "', the size comes from the block");
    area.projection = projection;
    return area;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Json::Value areaProjection(const AreaPreset& theArea, double theWidth, double theHeight)
{
  Json::Value projection = theArea.projection;
  projection["xsize"] = theWidth;
  projection["ysize"] = theHeight;
  return projection;
}

// ----------------------------------------------------------------------
// Symbol-set mappings
// ----------------------------------------------------------------------

SymbolMapping parseSymbolMapping(const Json::Value& theJson, const std::string& theSet)
{
  try
  {
    const std::string context = "Symbol mapping '" + theSet + "'";
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, context + " must be a JSON object");
    rejectUnknown(theJson, {"parameter", "values", "scale", "title"}, context);

    SymbolMapping mapping;
    if (theJson.isMember("parameter"))
    {
      if (!theJson["parameter"].isString() || theJson["parameter"].asString().empty())
        throw Fmi::Exception(BCP, context + ": 'parameter' must be a non-empty string");
      mapping.parameter = theJson["parameter"].asString();
    }
    if (theJson.isMember("scale"))
    {
      mapping.scale = numberOf(theJson["scale"], context + ": 'scale'");
      if (*mapping.scale <= 0)
        throw Fmi::Exception(BCP, context + ": 'scale' must be positive");
    }
    if (!theJson.isMember("values") || !theJson["values"].isObject() || theJson["values"].empty())
      throw Fmi::Exception(BCP, context + ": 'values' must be a non-empty object");

    for (const auto& key : theJson["values"].getMemberNames())
    {
      double value = 0;
      try
      {
        std::size_t used = 0;
        value = std::stod(key, &used);
        if (used != key.size())
          throw std::invalid_argument(key);
      }
      catch (...)
      {
        throw Fmi::Exception(BCP, context + ": the value '" + key + "' is not a number");
      }
      const auto& name = theJson["values"][key];
      if (!name.isString() || name.asString().empty())
        throw Fmi::Exception(BCP, context + ": the symbol of value '" + key +
                                      "' must be a non-empty string");
      mapping.values.emplace_back(value, name.asString());
    }
    std::sort(mapping.values.begin(), mapping.values.end());
    return mapping;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Json::Value symbolCellEntries(const SymbolMapping& theMapping, const std::string& theSet)
{
  Json::Value entries(Json::arrayValue);
  for (const auto& [value, name] : theMapping.values)
  {
    Json::Value e(Json::objectValue);
    if (value == std::floor(value))
      e["value"] = static_cast<Json::Int64>(value);
    else
      e["value"] = value;
    e["symbol"] = theSet + "/" + name;
    entries.append(e);
  }
  return entries;
}

// ----------------------------------------------------------------------
// Smoothing
// ----------------------------------------------------------------------

double pseudoGaussianVariance(double theFactor, double theRadius)
{
  if (theFactor < 0 || theRadius <= 0)
    throw Fmi::Exception(BCP, "PseudoGaussian needs a positive radius and a factor >= 0");
  const int n = 2000;  // even, Simpson
  const double h = theRadius / n;
  double num = 0;
  double den = 0;
  for (int i = 0; i <= n; i++)
  {
    const double r = i * h;
    const double w = theRadius * theRadius / (theRadius * theRadius + theFactor * theFactor * r * r);
    const double c = (i == 0 || i == n) ? 1.0 : (i % 2 ? 4.0 : 2.0);
    num += c * r * r * r * w;
    den += c * r * w;
  }
  return 0.5 * num / den;
}

std::optional<BoxSmoother> shape2psSmoother(double theVariancePx2, double theCellPixels)
{
  if (theCellPixels <= 0)
    throw Fmi::Exception(BCP, "The grid cell size in pixels must be positive");
  const double target = theVariancePx2 / (theCellPixels * theCellPixels);
  if (target < 0.5)
    return {};

  auto boxVariance = [](int r, int p) { return p * ((2.0 * r + 1) * (2.0 * r + 1) - 1) / 12.0; };

  std::optional<BoxSmoother> best;
  double best_error = 1e300;
  for (int p = 2; p <= 4; p++)
  {
    // the radius whose variance is closest to the target
    int radius = 1;
    double error = 1e300;
    for (int r = 1; r < 1000; r++)
    {
      const double e = std::fabs(boxVariance(r, p) - target);
      if (e < error)
      {
        error = e;
        radius = r;
      }
      if (boxVariance(r, p) > target)
        break;
    }
    const double relative = error / target;
    if (relative <= 0.15)
      return BoxSmoother{radius, p};
    if (relative < best_error)
    {
      best_error = relative;
      best = BoxSmoother{radius, p};
    }
  }
  return best;
}

double areaMetresPerPixel(const Json::Value& theProjection)
{
  const auto crs = theProjection.get("crs", "").asString();
  const std::string bboxcrs = theProjection.get("bboxcrs", crs).asString();
  if (theProjection.isMember("x1") && theProjection.isMember("x2") &&
      theProjection.isMember("xsize"))
  {
    for (const auto& s : {crs, bboxcrs})
      if (s == "EPSG:4326" || s.find("longlat") != std::string::npos ||
          s.find("latlong") != std::string::npos)
        throw Fmi::Exception(BCP, "The smoothing needs a projected area, not a geographic one");
    const double xsize = theProjection["xsize"].asDouble();
    if (xsize <= 0)
      throw Fmi::Exception(BCP, "The block width must be positive");
    return std::fabs(theProjection["x2"].asDouble() - theProjection["x1"].asDouble()) / xsize;
  }
  if (theProjection.isMember("resolution"))
    return JsonTools::parse_length_km(theProjection["resolution"], "resolution") * 1000.0;
  throw Fmi::Exception(BCP, "The smoothing needs an area with x1, x2 or with a resolution");
}

// ----------------------------------------------------------------------
// Superblocks
// ----------------------------------------------------------------------

SuperBlockDefinition parseSuperBlock(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    const std::string context = "Superblock '" + theName + "'";
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, context + " definition must be a JSON object");
    rejectUnknown(theJson, {"title", "description", "parameters", "width", "height", "layers", "refs"},
                  context);

    SuperBlockDefinition def;
    if (theJson.isMember("title"))
      def.title = theJson["title"].asString();
    if (theJson.isMember("description"))
      def.description = theJson["description"].asString();
    if (theJson.isMember("width"))
      def.width = numberOf(theJson["width"], context + ": 'width'");
    if (theJson.isMember("height"))
      def.height = numberOf(theJson["height"], context + ": 'height'");

    if (!theJson.isMember("layers") || !theJson["layers"].isArray())
      throw Fmi::Exception(BCP, context + ": 'layers' must be an array");
    def.layers = theJson["layers"];

    if (theJson.isMember("parameters"))
    {
      if (!theJson["parameters"].isObject())
        throw Fmi::Exception(BCP, context + ": 'parameters' must be an object");
      for (const auto& name : theJson["parameters"].getMemberNames())
      {
        const std::string pc = context + " parameter '" + name + "'";
        if (wholeReference("$" + name).empty())
          throw Fmi::Exception(BCP, pc + ": the name may contain only letters, digits and _");
        const auto& p = theJson["parameters"][name];
        if (!p.isObject())
          throw Fmi::Exception(BCP, pc + " must be an object");
        rejectUnknown(p, {"type", "default", "label", "choices", "min", "max"}, pc);

        SuperParameter param;
        if (!p.isMember("type") || !p["type"].isString())
          throw Fmi::Exception(BCP, pc + ": 'type' is required");
        param.type = p["type"].asString();
        if (param.type != "int" && param.type != "number" && param.type != "string" &&
            param.type != "bool" && param.type != "object" && param.type != "array")
          throw Fmi::Exception(BCP,
                               pc + ": type must be int, number, string, bool, object or array");
        if (p.isMember("label"))
          param.label = p["label"].asString();
        if (p.isMember("choices"))
        {
          if (!p["choices"].isArray() || p["choices"].empty())
            throw Fmi::Exception(BCP, pc + ": 'choices' must be a non-empty array");
          for (const auto& c : p["choices"])
            if (!typeMatches(param.type, c))
              throw Fmi::Exception(BCP, pc + ": a choice is not of the type " + param.type);
          param.choices = p["choices"];
        }
        if (p.isMember("min") || p.isMember("max"))
        {
          if (param.type != "int" && param.type != "number")
            throw Fmi::Exception(BCP, pc + ": min and max need an int or number type");
          if (p.isMember("min"))
            param.min = numberOf(p["min"], pc + ": 'min'");
          if (p.isMember("max"))
            param.max = numberOf(p["max"], pc + ": 'max'");
        }
        if (p.isMember("default"))
        {
          param.has_default = true;
          param.default_value = p["default"];
          if (!typeMatches(param.type, param.default_value))
            throw Fmi::Exception(BCP, pc + ": the default is not of the type " + param.type);
        }
        def.parameters[name] = param;
      }
    }
    return def;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Json::Value resolveSettings(const SuperBlockDefinition& theDefinition,
                            const Json::Value& theSettings,
                            const std::string& theName)
{
  try
  {
    const std::string context = "Superblock '" + theName + "'";
    if (!theSettings.isNull() && !theSettings.isObject())
      throw Fmi::Exception(BCP, context + ": 'settings' must be an object");

    for (const auto& name : theSettings.getMemberNames())
      if (theDefinition.parameters.find(name) == theDefinition.parameters.end())
        throw Fmi::Exception(BCP, context + ": unknown setting '" + name + "'");

    Json::Value values(Json::objectValue);
    for (const auto& [name, param] : theDefinition.parameters)
    {
      const std::string sc = context + " setting '" + name + "'";
      if (!theSettings.isMember(name))
      {
        if (!param.has_default)
          throw Fmi::Exception(BCP, sc + " is required, it has no default");
        values[name] = param.default_value;
        continue;
      }

      const auto& v = theSettings[name];
      if (!typeMatches(param.type, v))
        throw Fmi::Exception(BCP, sc + " must be of the type " + param.type);
      if (param.min && v.asDouble() < *param.min)
        throw Fmi::Exception(BCP, sc + " is below the minimum " + fmt::format("{}", *param.min));
      if (param.max && v.asDouble() > *param.max)
        throw Fmi::Exception(BCP, sc + " is above the maximum " + fmt::format("{}", *param.max));
      if (!param.choices.isNull())
      {
        bool found = false;
        for (const auto& c : param.choices)
          if (c == v)
            found = true;
        if (!found)
          throw Fmi::Exception(BCP, sc + " is not one of the choices");
      }
      values[name] = v;
    }
    return values;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Json::Value substituteParameters(const Json::Value& theTemplate,
                                 const Json::Value& theValues,
                                 const std::string& theName)
{
  try
  {
    // The layers array of a definition: the parts may have a repeat
    if (theTemplate.isArray())
      return substituteLayers(theTemplate, theValues, theName, {});
    return substitute(theTemplate, theValues, theName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void prefixQids(Json::Value& theLayers, const std::string& thePrefix)
{
  if (!theLayers.isArray())
    return;
  for (auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    if (layer.isMember("qid") && layer["qid"].isString() && !layer["qid"].asString().empty())
      layer["qid"] = thePrefix + "." + layer["qid"].asString();
    if (layer.isMember("layers"))
      prefixQids(layer["layers"], thePrefix);
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
