#include "LayerStyle.h"
#include "Text.h"
#include "../TextUtility.h"
#include <macgyver/Exception.h>
#include <ostream>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
std::ostream& operator<<(std::ostream& ost, const LayerStyle& layerStyle)
{
  ost << "name: " << layerStyle.name << '\n';
  ost << "title: " << (layerStyle.title ? layerStyle.title->dump() : "-") << '\n';
  ost << "abstract: " << (layerStyle.abstract ? layerStyle.abstract->dump() : "-") << '\n';
  ost << "LegendURL: \n";
  ost << " format: " << layerStyle.legend_url.format << '\n';
  ost << " online resource: " << layerStyle.legend_url.online_resource << '\n';

  return ost;
}

CTPP::CDT LayerStyle::getCapabilities(const std::string& language,
                                       const std::string& defaultLanguage) const
{
  try
  {
    CTPP::CDT style(CTPP::CDT::HASH_VAL);

    // Style name, title and abstract

    if (name.empty())
      throw Fmi::Exception::Trace(BCP, "WMS layer style must have a name!");
    style["name"] = name;

    // The title is mandatory in the response, one product without it must not break all of it
    // Text escaped in advance in the configuration is decoded, the response is escaped
    // when it is written
    style["title"] =
        (title ? Dali::decodeXmlEntities(title->translate(language, defaultLanguage)) : name);

    if (abstract)
      style["abstract"] = Dali::decodeXmlEntities(abstract->translate(language, defaultLanguage));

    // Style legend URL

    CTPP::CDT style_legend_url_list(CTPP::CDT::ARRAY_VAL);

    CTPP::CDT style_legend_url(CTPP::CDT::HASH_VAL);
    style_legend_url["format"] = legend_url.format;
    style_legend_url["online_resource"] = legend_url.online_resource;
    if (!legend_url.width.empty() && !legend_url.height.empty())
    {
      style_legend_url["width"] = legend_url.width;
      style_legend_url["height"] = legend_url.height;
    }

    style_legend_url_list.PushBack(style_legend_url);

    style["legend_url"] = style_legend_url_list;

#if 0
    // Style sheet not implemented

    CTPP::CDT style_style_sheet_url(CTPP::CDT::HASH_VAL);
    style_style_sheet_url["format"] = "css";
    style_style_sheet_url["online_resource"] = "http://www.www.wwws/style.css";
    style["style_sheet_url"] = style_style_sheet_url;

    // Style URL not implemented

    CTPP::CDT style_style_url(CTPP::CDT::HASH_VAL);
    style_style_url["format"] = "css";
    style_style_url["online_resource"] = "http://www.www.wwws/style.css";
    style["style_url"] = style_style_url;

#endif

    return style;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to convert LayerStyle to template output format");
  }
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
