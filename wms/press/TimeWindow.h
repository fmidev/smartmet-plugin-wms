// ======================================================================
/*!
 * \brief qdpress-compatible aggregation time windows
 *
 * Port of NFmiParamRect::UpdateModifierTimes + CalculatePeriodTime.
 */
// ======================================================================

#pragma once

#include <macgyver/DateTime.h>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
enum class LocalTimeRule
{
  TimeZone,
  Legacy
};

// Hours of the local day; relative windows are offsets from the hour of the first plot time
struct HourWindow
{
  int first;
  int last;
  bool relative = false;
};

struct WindowContext
{
  Fmi::DateTime first_plot_time;  // UTC
  Fmi::DateTime segment_time;     // UTC
  LocalTimeRule rule = LocalTimeRule::TimeZone;
  std::string tz;  // TimeZone rule
  double longitude = 0;
  bool legacy_dst = false;
  bool local = true;  // false means the hours are UTC
};

struct TimeRange
{
  Fmi::DateTime start;
  Fmi::DateTime end;
};

// Legacy qdpress longitude based offset (truncated hours, kept bug-compatible)
int legacyUtcOffsetHours(double longitude, bool dst);

// Throws Fmi::Exception if the window is invalid (first > last or first < -23)
TimeRange resolveWindow(const HourWindow& w, const WindowContext& ctx);
}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
