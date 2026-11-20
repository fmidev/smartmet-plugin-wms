#include "TimeWindow.h"
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <cmath>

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
Fmi::TimeZonePtr getZone(const WindowContext& ctx)
{
  return Fmi::TimeZoneFactory::instance().time_zone_from_string(ctx.tz);
}

// UTC -> local wall clock
Fmi::DateTime toLocal(const Fmi::DateTime& utc, const WindowContext& ctx)
{
  if (!ctx.local)
    return utc;
  if (ctx.rule == LocalTimeRule::Legacy)
    return utc + Fmi::Hours(legacyUtcOffsetHours(ctx.longitude, ctx.legacy_dst));
  return Fmi::LocalDateTime(utc, getZone(ctx)).local_time();
}

// local wall clock -> UTC. For ambiguous or nonexistent local times the macgyver
// default (Choose::AUTO) is used.
Fmi::DateTime toUtc(const Fmi::DateTime& local, const WindowContext& ctx)
{
  if (!ctx.local)
    return local;
  if (ctx.rule == LocalTimeRule::Legacy)
    return local - Fmi::Hours(legacyUtcOffsetHours(ctx.longitude, ctx.legacy_dst));
  return Fmi::LocalDateTime(local.date(), local.time_of_day(), getZone(ctx)).utc_time();
}

}  // namespace

int legacyUtcOffsetHours(double longitude, bool dst)
{
  const double d = dst ? 1.0 : 0.0;
  if (longitude > 0)
    return static_cast<int>(std::trunc((longitude + 7.5) / 15 + d));
  return -static_cast<int>(std::trunc((-longitude + 7.5) / 15 + d));
}

TimeRange resolveWindow(const HourWindow& w, const WindowContext& ctx)
{
  try
  {
    if (w.first > w.last || w.first < -23)
      throw Fmi::Exception(BCP, "Invalid press time window")
          .addParameter("first", std::to_string(w.first))
          .addParameter("last", std::to_string(w.last));

    const auto local_first = toLocal(ctx.first_plot_time, ctx);
    const auto base_date = local_first.date();
    const int plot_hour = static_cast<int>(local_first.time_of_day().hours());
    const auto shift = ctx.segment_time - ctx.first_plot_time;
    const auto shift_hours = shift.total_seconds() / 3600;

    auto resolve = [&](int h)
    {
      if (w.relative)
        h += plot_hour;
      int days = 0;
      if (h > 23)
      {
        days = h / 24;
        h %= 24;
      }
      else if (h < 0)
      {
        days = (-23 + h) / 24;
        h += 24;
      }
      Fmi::DateTime local(base_date + days, Fmi::Hours(h));
      local += Fmi::Hours(shift_hours);
      return toUtc(local, ctx);
    };

    return TimeRange{resolve(w.first), resolve(w.last)};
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
