#include "press/MinStroke.h"
#include <boost/spirit/include/qi.hpp>
#include <macgyver/Exception.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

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
const double Infinity = std::numeric_limits<double>::infinity();
const int MaxUseDepth = 16;
// Visits of the walk per element of the document before it gives up
const std::size_t VisitBudget = 20;
// ... but at least this many (a symbol of many elements at many use sites is legitimate; the
// walk does about 10^7 visits per second)
const std::size_t MinVisitBudget = 1000000;

struct Span
{
  std::size_t begin = 0;
  std::size_t end = 0;
};

// The 2x2 linear part of a transform: x' = a x + c y, y' = b x + d y
struct Linear
{
  double a = 1;
  double b = 0;
  double c = 0;
  double d = 1;
};

Linear operator*(const Linear& m, const Linear& t)
{
  return {
      m.a * t.a + m.c * t.b, m.b * t.a + m.d * t.b, m.a * t.c + m.c * t.d, m.b * t.c + m.d * t.d};
}

// The smaller singular value: the scale of the thinnest direction
double minScale(const Linear& m)
{
  const double t = m.a * m.a + m.b * m.b + m.c * m.c + m.d * m.d;
  const double det = m.a * m.d - m.b * m.c;
  const double disc = std::sqrt(std::max(0.0, t * t - 4 * det * det));
  return std::sqrt(std::max(0.0, (t - disc) / 2));
}

bool isSpace(char c)
{
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

std::string trim(const std::string& s)
{
  std::size_t b = 0;
  std::size_t e = s.size();
  while (b < e && isSpace(s[b]))
    ++b;
  while (e > b && isSpace(s[e - 1]))
    --e;
  return s.substr(b, e - b);
}

// A locale independent number at the start of the text, the position is moved past it.
// std::from_chars for double requires GCC 11, and RHEL8 has GCC 8.
bool parseDouble(const char*& p, const char* end, double& theValue)
{
  return boost::spirit::qi::parse(p, end, boost::spirit::qi::double_, theValue);
}

// All the numbers of a text like "1, 2 3e-1": separators are spaces and commas
std::vector<double> numbers(const std::string& s)
{
  std::vector<double> out;
  const char* p = s.data();
  const char* end = s.data() + s.size();
  while (p < end)
  {
    if (isSpace(*p) || *p == ',')
    {
      ++p;
      continue;
    }
    double v = 0;
    if (!parseDouble(p, end, v))
      return {};
    out.push_back(v);
  }
  return out;
}

// A transform list: the product of the linear parts of its functions
Linear parseTransform(const std::string& s)
{
  Linear m;
  std::size_t pos = 0;
  while (pos < s.size())
  {
    while (pos < s.size() && (isSpace(s[pos]) || s[pos] == ','))
      ++pos;
    const auto open = s.find('(', pos);
    if (open == std::string::npos)
      break;
    const auto close = s.find(')', open);
    if (close == std::string::npos)
      break;
    const auto name = trim(s.substr(pos, open - pos));
    const auto v = numbers(s.substr(open + 1, close - open - 1));
    Linear t;
    const double rad = (v.empty() ? 0 : v[0]) * M_PI / 180;
    if (name == "matrix" && v.size() == 6)
      t = {v[0], v[1], v[2], v[3]};
    else if (name == "scale" && !v.empty())
      t = {v[0], 0, 0, v.size() > 1 ? v[1] : v[0]};
    else if (name == "rotate" && !v.empty())
      t = {std::cos(rad), std::sin(rad), -std::sin(rad), std::cos(rad)};
    else if (name == "skewX" && !v.empty())
      t = {1, 0, std::tan(rad), 1};
    else if (name == "skewY" && !v.empty())
      t = {1, std::tan(rad), 0, 1};
    m = m * t;  // translate and unknown functions do not scale
    pos = close + 1;
  }
  return m;
}

// A plain length: a number with no unit or px; false for other units, percentages, keywords
bool parseLength(const std::string& s, double& theValue)
{
  const auto t = trim(s);
  if (t.empty())
    return false;
  const char* p = t.data();
  const char* end = t.data() + t.size();
  if (!parseDouble(p, end, theValue))
    return false;
  const std::string unit(p, end);
  return unit.empty() || unit == "px";
}

struct Element
{
  std::string name;
  int parent = -1;
  std::vector<int> children;
  std::map<std::string, Span> attrs;
  std::size_t tagClose = 0;  // position of the "/>" or ">" of the start tag
};

// One stroke-width declaration: an attribute, a property of a style attribute or of a CSS rule
struct Declaration
{
  Span value;  // the length in the source
  double width = 0;
  double scale = Infinity;  // the smallest scale where it is used
  bool usable = false;      // a plain positive length
};

// A property of a declaration block: the span of the value and its text
struct Property
{
  Span value;
  std::string text;
};

// The properties of a declaration block "a: b; c: d" in [theBegin, theEnd)
std::map<std::string, Property> parseDeclarations(const std::string& theSource,
                                                  std::size_t theBegin,
                                                  std::size_t theEnd)
{
  std::map<std::string, Property> out;
  std::size_t pos = theBegin;
  while (pos < theEnd)
  {
    auto semi = theSource.find(';', pos);
    if (semi == std::string::npos || semi > theEnd)
      semi = theEnd;
    const auto colon = theSource.find(':', pos);
    if (colon != std::string::npos && colon < semi)
    {
      const auto name = trim(theSource.substr(pos, colon - pos));
      std::size_t vb = colon + 1;
      std::size_t ve = semi;
      while (vb < ve && isSpace(theSource[vb]))
        ++vb;
      while (ve > vb && isSpace(theSource[ve - 1]))
        --ve;
      // "!important" stays: only the length before it is the value
      const auto bang = theSource.find('!', vb);
      if (bang != std::string::npos && bang < ve)
      {
        ve = bang;
        while (ve > vb && isSpace(theSource[ve - 1]))
          --ve;
      }
      out[name] = Property{{vb, ve}, theSource.substr(vb, ve - vb)};
    }
    pos = semi + 1;
  }
  return out;
}

// A simple selector: the last compound of a selector (tag, classes, id)
struct Selector
{
  std::string tag;
  std::vector<std::string> classes;
  std::string id;
  int specificity = 0;
};

Selector parseSelector(const std::string& theText)
{
  // the last compound of a complex selector, without pseudo classes and attribute selectors
  std::string s = trim(theText);
  const auto last = s.find_last_of(" \t\n\r>+~");
  if (last != std::string::npos)
    s = s.substr(last + 1);
  std::string clean;
  int bracket = 0;
  for (char ch : s)
  {
    if (ch == '[')
      ++bracket;
    else if (ch == ']')
      --bracket;
    else if (bracket == 0)
      clean += ch;
  }
  const auto colon = clean.find(':');
  if (colon != std::string::npos)
    clean = clean.substr(0, colon);

  Selector sel;
  std::size_t pos = 0;
  auto token = [&](std::size_t from)
  {
    std::size_t e = from;
    while (e < clean.size() && clean[e] != '.' && clean[e] != '#')
      ++e;
    return e;
  };
  auto e = token(0);
  sel.tag = clean.substr(0, e);
  if (sel.tag == "*")
    sel.tag.clear();
  if (!sel.tag.empty())
    sel.specificity += 1;
  pos = e;
  while (pos < clean.size())
  {
    const char kind = clean[pos];
    e = token(pos + 1);
    const auto name = clean.substr(pos + 1, e - pos - 1);
    if (kind == '.')
    {
      sel.classes.push_back(name);
      sel.specificity += 100;
    }
    else
    {
      sel.id = name;
      sel.specificity += 10000;
    }
    pos = e;
  }
  return sel;
}

struct Rule
{
  std::vector<Selector> selectors;
  int strokeWidth = -1;   // declaration index
  int strokeState = -1;   // -1 unset, 0 none, 1 paint
  int vectorEffect = -1;  // -1 unset, 0 other, 1 non-scaling-stroke
};

class Document
{
 public:
  Document(const std::string& theSource) : src(theSource) { parse(); }

  std::string rewrite(double theMinWidth);

 private:
  void parse();
  void parseCss(std::size_t theBegin, std::size_t theEnd);
  void resolve();
  void visit(int theIndex,
             const Linear& theParent,
             int theDecl,
             int theStroke,
             int theDepth,
             bool theViaUse);
  int declaration(const Span& theSpan);
  std::string attr(int theIndex, const char* theName) const;

  const std::string& src;
  std::vector<Element> elements;
  std::vector<Declaration> decls;
  std::vector<Rule> rules;
  std::map<std::string, int> ids;

  // per element: the stroke-width declaration, stroke (-1 unset, 0 none, 1 paint), the
  // vector effect and the transform
  std::vector<int> ownDecl;
  std::vector<int> ownStroke;
  std::vector<bool> nonScaling;
  std::vector<Linear> transforms;
  std::vector<double> defaultScale;  // shapes with a stroke and no declared width
  double rootScale = 1;

  // Guards of the walk: the use targets on the current use chain (a use that refers to itself
  // or to an ancestor draws nothing in SVG), and a budget of visits so that uses fanned out
  // over many levels (8 uses of a group of 8 uses ...) cannot make the walk exponential
  std::vector<char> onUseStack;
  std::size_t visits = 0;
  std::size_t budget = 0;
  bool exhausted = false;
};

std::string Document::attr(int theIndex, const char* theName) const
{
  const auto& attrs = elements[theIndex].attrs;
  const auto it = attrs.find(theName);
  if (it == attrs.end())
    return {};
  return src.substr(it->second.begin, it->second.end - it->second.begin);
}

int Document::declaration(const Span& theSpan)
{
  Declaration d;
  d.value = theSpan;
  d.usable =
      parseLength(src.substr(theSpan.begin, theSpan.end - theSpan.begin), d.width) && d.width > 0;
  decls.push_back(d);
  return static_cast<int>(decls.size()) - 1;
}

void Document::parse()
{
  std::vector<int> stack;
  std::size_t pos = 0;
  const std::size_t n = src.size();
  while (pos < n)
  {
    const auto lt = src.find('<', pos);
    const bool inStyle = !stack.empty() && elements[stack.back()].name == "style";
    if (lt == std::string::npos)
      break;
    if (inStyle && lt > pos)
      parseCss(pos, lt);

    if (src.compare(lt, 4, "<!--") == 0)
    {
      const auto e = src.find("-->", lt + 4);
      pos = (e == std::string::npos ? n : e + 3);
      continue;
    }
    if (src.compare(lt, 9, "<![CDATA[") == 0)
    {
      const auto e = src.find("]]>", lt + 9);
      const auto end = (e == std::string::npos ? n : e);
      if (inStyle)
        parseCss(lt + 9, end);
      pos = (e == std::string::npos ? n : e + 3);
      continue;
    }
    if (src.compare(lt, 2, "<?") == 0)
    {
      const auto e = src.find("?>", lt + 2);
      pos = (e == std::string::npos ? n : e + 2);
      continue;
    }
    if (src.compare(lt, 2, "<!") == 0)
    {
      const auto e = src.find('>', lt + 2);
      pos = (e == std::string::npos ? n : e + 1);
      continue;
    }
    if (src.compare(lt, 2, "</") == 0)
    {
      const auto e = src.find('>', lt + 2);
      const auto name = trim(src.substr(lt + 2, (e == std::string::npos ? n : e) - lt - 2));
      // pop to the matching element (tolerant to unbalanced tags)
      for (auto i = stack.size(); i > 0; --i)
        if (elements[stack[i - 1]].name == name)
        {
          stack.resize(i - 1);
          break;
        }
      pos = (e == std::string::npos ? n : e + 1);
      continue;
    }

    // a start tag
    Element el;
    std::size_t p = lt + 1;
    while (p < n && !isSpace(src[p]) && src[p] != '>' && src[p] != '/')
      ++p;
    el.name = src.substr(lt + 1, p - lt - 1);
    bool selfClosing = false;
    while (p < n)
    {
      while (p < n && isSpace(src[p]))
        ++p;
      if (p >= n)
        break;
      if (src[p] == '>')
      {
        el.tagClose = p;
        ++p;
        break;
      }
      if (src[p] == '/' && p + 1 < n && src[p + 1] == '>')
      {
        el.tagClose = p;
        selfClosing = true;
        p += 2;
        break;
      }
      const auto nb = p;
      while (p < n && !isSpace(src[p]) && src[p] != '=' && src[p] != '>' && src[p] != '/')
        ++p;
      const auto name = src.substr(nb, p - nb);
      while (p < n && isSpace(src[p]))
        ++p;
      if (p < n && src[p] == '=')
      {
        ++p;
        while (p < n && isSpace(src[p]))
          ++p;
        if (p < n && (src[p] == '"' || src[p] == '\''))
        {
          const char q = src[p];
          const auto vb = p + 1;
          const auto ve = src.find(q, vb);
          if (ve == std::string::npos)
          {
            p = n;
            break;
          }
          el.attrs[name] = {vb, ve};
          p = ve + 1;
        }
        else
        {
          const auto vb = p;
          while (p < n && !isSpace(src[p]) && src[p] != '>')
            ++p;
          el.attrs[name] = {vb, p};
        }
      }
      else if (p == nb)
        ++p;  // a stray character
    }
    el.parent = stack.empty() ? -1 : stack.back();
    const int index = static_cast<int>(elements.size());
    if (el.parent >= 0)
      elements[el.parent].children.push_back(index);
    elements.push_back(std::move(el));
    if (!selfClosing)
      stack.push_back(index);
    pos = p;
  }
}

void Document::parseCss(std::size_t theBegin, std::size_t theEnd)
{
  std::size_t pos = theBegin;
  while (pos < theEnd)
  {
    // comments
    const auto open = src.find('{', pos);
    if (open == std::string::npos || open >= theEnd)
      return;
    auto comment = src.find("/*", pos);
    if (comment != std::string::npos && comment < open)
    {
      const auto e = src.find("*/", comment + 2);
      pos = (e == std::string::npos || e >= theEnd) ? theEnd : e + 2;
      continue;
    }
    const auto selector = trim(src.substr(pos, open - pos));
    if (!selector.empty() && selector[0] == '@')
    {
      // an at-rule block: skipped with its nested blocks
      int depth = 0;
      std::size_t p = open;
      for (; p < theEnd; ++p)
      {
        if (src[p] == '{')
          ++depth;
        else if (src[p] == '}' && --depth == 0)
          break;
      }
      pos = p + 1;
      continue;
    }
    auto close = src.find('}', open);
    if (close == std::string::npos || close > theEnd)
      close = theEnd;
    Rule rule;
    std::size_t s = 0;
    while (s <= selector.size())
    {
      auto comma = selector.find(',', s);
      if (comma == std::string::npos)
        comma = selector.size();
      const auto one = trim(selector.substr(s, comma - s));
      if (!one.empty())
        rule.selectors.push_back(parseSelector(one));
      s = comma + 1;
    }
    const auto props = parseDeclarations(src, open + 1, close);
    auto it = props.find("stroke-width");
    if (it != props.end())
      rule.strokeWidth = declaration(it->second.value);
    it = props.find("stroke");
    if (it != props.end())
      rule.strokeState = (trim(it->second.text) == "none" ? 0 : 1);
    it = props.find("vector-effect");
    if (it != props.end())
      rule.vectorEffect = (trim(it->second.text) == "non-scaling-stroke" ? 1 : 0);
    if (rule.strokeWidth >= 0 || rule.strokeState >= 0 || rule.vectorEffect >= 0)
      rules.push_back(rule);
    pos = close + 1;
  }
}

bool matches(const Selector& theSelector,
             const std::string& theTag,
             const std::set<std::string>& theClasses,
             const std::string& theId)
{
  if (!theSelector.tag.empty() && theSelector.tag != theTag)
    return false;
  if (!theSelector.id.empty() && theSelector.id != theId)
    return false;
  for (const auto& c : theSelector.classes)
    if (theClasses.count(c) == 0)
      return false;
  return true;
}

void Document::resolve()
{
  const auto count = elements.size();
  ownDecl.assign(count, -1);
  ownStroke.assign(count, -1);
  nonScaling.assign(count, false);
  transforms.assign(count, Linear());
  defaultScale.assign(count, Infinity);

  for (std::size_t i = 0; i < count; i++)
  {
    const int idx = static_cast<int>(i);
    const auto id = attr(idx, "id");
    if (!id.empty())
      ids.emplace(id, idx);

    // presentation attributes (the lowest precedence)
    auto it = elements[i].attrs.find("stroke-width");
    if (it != elements[i].attrs.end())
      ownDecl[i] = declaration(it->second);
    if (elements[i].attrs.count("stroke") != 0)
      ownStroke[i] = (trim(attr(idx, "stroke")) == "none" ? 0 : 1);
    if (elements[i].attrs.count("vector-effect") != 0)
      nonScaling[i] = (trim(attr(idx, "vector-effect")) == "non-scaling-stroke");

    // the matching CSS rules: the most specific, then the last one
    std::set<std::string> classes;
    {
      const auto cls = attr(idx, "class");
      std::size_t p = 0;
      while (p < cls.size())
      {
        while (p < cls.size() && isSpace(cls[p]))
          ++p;
        auto e = p;
        while (e < cls.size() && !isSpace(cls[e]))
          ++e;
        if (e > p)
          classes.insert(cls.substr(p, e - p));
        p = e;
      }
    }
    int bestWidth = -1;
    int bestStroke = -1;
    int bestEffect = -1;
    int specWidth = -1;
    int specStroke = -1;
    int specEffect = -1;
    for (const auto& rule : rules)
      for (const auto& sel : rule.selectors)
      {
        if (!matches(sel, elements[i].name, classes, id))
          continue;
        if (rule.strokeWidth >= 0 && sel.specificity >= specWidth)
        {
          specWidth = sel.specificity;
          bestWidth = rule.strokeWidth;
        }
        if (rule.strokeState >= 0 && sel.specificity >= specStroke)
        {
          specStroke = sel.specificity;
          bestStroke = rule.strokeState;
        }
        if (rule.vectorEffect >= 0 && sel.specificity >= specEffect)
        {
          specEffect = sel.specificity;
          bestEffect = rule.vectorEffect;
        }
      }
    if (bestWidth >= 0)
      ownDecl[i] = bestWidth;
    if (bestStroke >= 0)
      ownStroke[i] = bestStroke;
    if (bestEffect >= 0)
      nonScaling[i] = (bestEffect == 1);

    // the style attribute (the highest precedence)
    it = elements[i].attrs.find("style");
    if (it != elements[i].attrs.end())
    {
      const auto props = parseDeclarations(src, it->second.begin, it->second.end);
      auto p = props.find("stroke-width");
      if (p != props.end())
        ownDecl[i] = declaration(p->second.value);
      p = props.find("stroke");
      if (p != props.end())
        ownStroke[i] = (trim(p->second.text) == "none" ? 0 : 1);
      p = props.find("vector-effect");
      if (p != props.end())
        nonScaling[i] = (trim(p->second.text) == "non-scaling-stroke");
    }

    const auto t = attr(idx, "transform");
    if (!t.empty())
      transforms[i] = parseTransform(t);
  }
}

bool isShape(const std::string& theName)
{
  static const std::set<std::string> shapes{"path",
                                            "rect",
                                            "circle",
                                            "ellipse",
                                            "line",
                                            "polyline",
                                            "polygon",
                                            "text",
                                            "tspan",
                                            "textPath"};
  return shapes.count(theName) != 0;
}

bool isHidden(const std::string& theName)
{
  // containers whose content is drawn only through a reference (use) or not at all
  static const std::set<std::string> hidden{"defs",
                                            "symbol",
                                            "clipPath",
                                            "mask",
                                            "marker",
                                            "pattern",
                                            "linearGradient",
                                            "radialGradient",
                                            "filter",
                                            "style",
                                            "title",
                                            "desc",
                                            "metadata",
                                            "script"};
  return hidden.count(theName) != 0;
}

// The scale of a viewBox "x y w h" drawn into w2 x h2 (uniform, preserveAspectRatio meet)
double viewBoxScale(const std::string& theViewBox,
                    const std::string& theWidth,
                    const std::string& theHeight)
{
  const auto vb = numbers(theViewBox);
  double w = 0;
  double h = 0;
  if (vb.size() != 4 || !(vb[2] > 0) || !(vb[3] > 0) || !parseLength(theWidth, w) ||
      !parseLength(theHeight, h) || !(w > 0) || !(h > 0))
    return 1;
  return std::min(w / vb[2], h / vb[3]);
}

void Document::visit(
    int theIndex, const Linear& theParent, int theDecl, int theStroke, int theDepth, bool theViaUse)
{
  const auto& el = elements[theIndex];
  if (!theViaUse && isHidden(el.name))
    return;
  if (exhausted || ++visits > budget)
  {
    exhausted = true;
    return;
  }

  Linear m = theParent;
  if (el.name != "symbol")
    m = m * transforms[theIndex];
  const int decl = (ownDecl[theIndex] >= 0 ? ownDecl[theIndex] : theDecl);
  const int stroke = (ownStroke[theIndex] >= 0 ? ownStroke[theIndex] : theStroke);

  if (isShape(el.name))
  {
    const double scale = nonScaling[theIndex] ? rootScale : minScale(m);
    if (decl >= 0)
      decls[decl].scale = std::min(decls[decl].scale, scale);
    else if (stroke == 1)
      defaultScale[theIndex] = std::min(defaultScale[theIndex], scale);
  }

  if (el.name == "use")
  {
    if (theDepth >= MaxUseDepth)
      return;
    auto href = attr(theIndex, "xlink:href");
    if (href.empty())
      href = attr(theIndex, "href");
    if (href.size() < 2 || href[0] != '#')
      return;
    const auto it = ids.find(href.substr(1));
    if (it == ids.end())
      return;
    // A reference cycle draws nothing
    if (onUseStack[it->second] != 0)
      return;
    onUseStack[it->second] = 1;
    Linear inner = m;
    const auto& target = elements[it->second];
    if (target.name == "symbol")
    {
      const double s = viewBoxScale(
          attr(it->second, "viewBox"), attr(theIndex, "width"), attr(theIndex, "height"));
      inner = inner * Linear{s, 0, 0, s};
      // the content of the symbol inherits from the symbol, the symbol from the use
      const int sdecl = (ownDecl[it->second] >= 0 ? ownDecl[it->second] : decl);
      const int sstroke = (ownStroke[it->second] >= 0 ? ownStroke[it->second] : stroke);
      for (int child : target.children)
        visit(child, inner, sdecl, sstroke, theDepth + 1, false);
    }
    else
      visit(it->second, inner, decl, stroke, theDepth + 1, true);
    onUseStack[it->second] = 0;
    return;
  }

  for (int child : el.children)
    visit(child, m, decl, stroke, theDepth, false);
}

std::string format(double theValue)
{
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%.6g", theValue);
  return buffer;
}

std::string Document::rewrite(double theMinWidth)
{
  resolve();
  if (elements.empty())
    return src;

  // the root: its viewBox scale
  const int root = 0;
  if (elements[root].name == "svg")
    rootScale = viewBoxScale(attr(root, "viewBox"), attr(root, "width"), attr(root, "height"));
  const Linear start{rootScale, 0, 0, rootScale};
  onUseStack.assign(elements.size(), 0);
  budget = std::max<std::size_t>(VisitBudget * elements.size(), MinVisitBudget);
  visit(root, start, -1, -1, 0, false);
  if (exhausted)
  {
    // The document is returned unchanged
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true))
      std::cerr << "Warning: press.preview.min_stroke_width: the uses of an SVG document need "
                   "more than "
                << VisitBudget << " visits per element (at least " << MinVisitBudget
                << "), the stroke widths are not raised (logged once)\n";
    return src;
  }

  // the edits from the end of the source to the beginning
  struct Edit
  {
    std::size_t begin;
    std::size_t end;
    std::string text;
  };
  std::vector<Edit> edits;
  // a little below the minimum: a width exactly at it after rounding is not rewritten
  const double limit = theMinWidth * (1 - 1e-9);
  for (const auto& d : decls)
    if (d.usable && d.scale < Infinity && d.scale > 0 && d.width * d.scale < limit)
      edits.push_back({d.value.begin, d.value.end, format(theMinWidth / d.scale)});
  for (std::size_t i = 0; i < elements.size(); i++)
  {
    const double scale = defaultScale[i];
    if (scale < Infinity && scale > 0 && scale < limit)
      edits.push_back({elements[i].tagClose,
                       elements[i].tagClose,
                       " stroke-width=\"" + format(theMinWidth / scale) + "\""});
  }
  if (edits.empty())
    return src;
  std::sort(
      edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.begin > b.begin; });
  std::string out = src;
  for (const auto& e : edits)
    out.replace(e.begin, e.end - e.begin, e.text);
  return out;
}

}  // namespace

std::string raiseStrokeWidths(const std::string& theSvg, double theMinWidth)
{
  try
  {
    if (!(theMinWidth > 0))
      return theSvg;
    Document doc(theSvg);
    return doc.rewrite(theMinWidth);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
