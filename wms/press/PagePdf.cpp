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
    GError* error = nullptr;
    RsvgHandle* handle = rsvg_handle_new_from_stream_sync(stream, nullptr, flags, nullptr, &error);
    g_object_unref(stream);
    if (handle == nullptr)
    {
      const std::string message =
          (error != nullptr && error->message != nullptr) ? error->message : "unknown error";
      if (error != nullptr)
        g_error_free(error);
      throw Fmi::Exception(BCP, "Failed to get rsvg handle on the SVG data")
          .addParameter("Error", message);
    }
    if (error != nullptr)
      g_error_free(error);

    std::string buffer;
    cairo_surface_t* surface = cairo_pdf_surface_create_for_stream(
        appendToBuffer, &buffer, thePage.totalWidth(), thePage.totalHeight());
    cairo_t* cr = cairo_create(surface);

    // Only librsvg API available in RHEL8 (2.42): the SVG is rendered in user units at its own
    // (exact) size onto a surface of the same exact size
    const bool rendered = rsvg_handle_render_cairo(handle, cr);
    const auto cr_status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_finish(surface);
    const auto surface_status = cairo_surface_status(surface);
    cairo_surface_destroy(surface);
    g_object_unref(handle);

    if (!rendered || cr_status != CAIRO_STATUS_SUCCESS || surface_status != CAIRO_STATUS_SUCCESS)
      throw Fmi::Exception(BCP, "Rendering the press page PDF failed")
          .addParameter("Cairo",
                        cairo_status_to_string(cr_status != CAIRO_STATUS_SUCCESS ? cr_status
                                                                                 : surface_status));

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
