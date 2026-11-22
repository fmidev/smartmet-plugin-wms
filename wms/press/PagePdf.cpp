#include "press/PagePdf.h"
#include <cairo/cairo-pdf.h>
#include <cairo/cairo.h>
#include <gio/gio.h>
#include <librsvg/rsvg.h>
#include <macgyver/Exception.h>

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
cairo_status_t appendToBuffer(void* theClosure,
                              const unsigned char* theData,
                              unsigned int theLength)
{
  static_cast<std::string*>(theClosure)->append(reinterpret_cast<const char*>(theData), theLength);
  return CAIRO_STATUS_SUCCESS;
}
}  // namespace

std::string pageSvgToPdf(const std::string& theSvg, const PageGeometry& thePage)
{
  try
  {
    // Same input rules as Giza::Svg::topdf: no entity declarations, libxml2 limits lifted only
    // for large inputs
    if (theSvg.find("<!ENTITY") != std::string::npos)
      throw Fmi::Exception(BCP, "SVG input with XML entity declarations is not supported");

    const std::size_t default_limit = 10 * 1000 * 1000;
    const auto flags =
        (theSvg.size() >= default_limit ? RSVG_HANDLE_FLAG_UNLIMITED : RSVG_HANDLE_FLAGS_NONE);

    const auto* indata = reinterpret_cast<const guint8*>(theSvg.c_str());
    GInputStream* stream = g_memory_input_stream_new_from_data(indata, theSvg.size(), nullptr);
    RsvgHandle* handle = rsvg_handle_new_from_stream_sync(stream, nullptr, flags, nullptr, nullptr);
    g_object_unref(stream);
    if (handle == nullptr)
      throw Fmi::Exception(BCP, "Failed to get rsvg handle on the SVG data");

    std::string buffer;
    cairo_surface_t* surface = cairo_pdf_surface_create_for_stream(
        appendToBuffer, &buffer, thePage.totalWidth(), thePage.totalHeight());
    cairo_t* cr = cairo_create(surface);

    RsvgRectangle viewport = {0, 0, thePage.totalWidth(), thePage.totalHeight()};
    GError* error = nullptr;
    const bool ok = rsvg_handle_render_document(handle, cr, &viewport, &error);
    std::string message = (error ? error->message : "");
    if (error)
      g_error_free(error);

    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    g_object_unref(handle);

    if (!ok)
      throw Fmi::Exception(BCP, "Rendering the press page PDF failed")
          .addParameter("Error", message);

    return buffer;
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
