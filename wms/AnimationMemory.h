// ======================================================================
/*!
 * \brief Checked memory estimate for server-side animation rendering
 */
// ======================================================================

#pragma once

#include <cstdint>
#include <limits>
#include <optional>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// Each retained frame is ARGB (four bytes per pixel). Reserve another ARGB-sized
// buffer for encoder work and a small fixed amount for per-frame encoder state.
constexpr std::uint64_t animationBytesPerPixel = 2 * sizeof(std::uint32_t);
constexpr std::uint64_t animationOverheadPerFrame = 64 * 1024;

inline std::optional<std::uint64_t> animationMemoryEstimate(std::uint64_t width,
                                                            std::uint64_t height,
                                                            std::uint64_t frames,
                                                            std::uint64_t svgBytes,
                                                            std::uint64_t svgCopies)
{
  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  if (width != 0 && height > maximum / width)
    return std::nullopt;
  const auto pixels = width * height;

  if (pixels != 0 && frames > maximum / pixels)
    return std::nullopt;
  const auto animationPixels = pixels * frames;

  if (animationPixels != 0 && animationBytesPerPixel > maximum / animationPixels)
    return std::nullopt;
  auto estimate = animationPixels * animationBytesPerPixel;

  if (frames != 0 && animationOverheadPerFrame > (maximum - estimate) / frames)
    return std::nullopt;
  estimate += frames * animationOverheadPerFrame;

  if (svgCopies != 0 && svgBytes > (maximum - estimate) / svgCopies)
    return std::nullopt;
  estimate += svgBytes * svgCopies;

  return estimate;
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
