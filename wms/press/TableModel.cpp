#include "press/TableModel.h"
#include <macgyver/Hash.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
const std::string& TableLocation::displayName(const std::string& theLanguage) const
{
  auto it = display.find(theLanguage);
  if (it != display.end())
    return it->second;
  return name;
}

std::size_t TableGeometry::row(std::size_t theLocation, std::size_t theTime) const
{
  return transpose ? theTime : theLocation;
}

std::size_t TableGeometry::column(std::size_t theLocation, std::size_t theTime) const
{
  return transpose ? theLocation : theTime;
}

CellRect TableGeometry::cell(std::size_t theLocation, std::size_t theTime) const
{
  const auto r = row(theLocation, theTime);
  const auto c = column(theLocation, theTime);
  return {x + header_column_width + static_cast<double>(c) * column_width,
          y + header_row_height + static_cast<double>(r) * row_height,
          column_width,
          row_height};
}

CellRect TableGeometry::rowHeader(std::size_t theIndex) const
{
  return {x,
          y + header_row_height + static_cast<double>(theIndex) * row_height,
          header_column_width,
          row_height};
}

CellRect TableGeometry::columnHeader(std::size_t theIndex) const
{
  return {x + header_column_width + static_cast<double>(theIndex) * column_width,
          y,
          column_width,
          header_row_height};
}

double TableGeometry::width(std::size_t theColumns) const
{
  return header_column_width + static_cast<double>(theColumns) * column_width;
}

double TableGeometry::height(std::size_t theRows) const
{
  return header_row_height + static_cast<double>(theRows) * row_height;
}

std::size_t TableGeometry::hash_value() const
{
  auto hash = Fmi::hash_value(x);
  Fmi::hash_combine(hash, Fmi::hash_value(y));
  Fmi::hash_combine(hash, Fmi::hash_value(row_height));
  Fmi::hash_combine(hash, Fmi::hash_value(column_width));
  Fmi::hash_combine(hash, Fmi::hash_value(header_column_width));
  Fmi::hash_combine(hash, Fmi::hash_value(header_row_height));
  Fmi::hash_combine(hash, Fmi::hash_value(transpose));
  return hash;
}

bool isStriped(std::size_t theRow, int theEvery, int theOffset)
{
  if (theEvery <= 0)
    return false;
  const auto row = static_cast<long>(theRow);
  if (row < theOffset)
    return false;
  return (row - theOffset) % theEvery == 0;
}

std::size_t ClassRule::hash_value() const
{
  auto hash = Fmi::hash_value(lolimit);
  Fmi::hash_combine(hash, Fmi::hash_value(hilimit));
  Fmi::hash_combine(hash, Fmi::hash_value(negative));
  Fmi::hash_combine(hash, Fmi::hash_value(css_class));
  return hash;
}

std::optional<std::string> cellClass(const std::vector<ClassRule>& theRules,
                                     double theValue,
                                     bool thePrintsNegative)
{
  for (const auto& rule : theRules)
  {
    if (rule.lolimit && theValue < *rule.lolimit)
      continue;
    if (rule.hilimit && theValue >= *rule.hilimit)
      continue;
    if (rule.negative && *rule.negative != thePrintsNegative)
      continue;
    return rule.css_class;
  }
  return {};
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
