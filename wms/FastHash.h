// ======================================================================
/*!
 * \brief Fast hash of large buffers
 *
 * The XXH64 algorithm (seed 0), which hashes at about the memory bandwidth.
 * std::hash of a string_view is several times slower, which shows when
 * hashing the values of a global grid for every request.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace FastHash
{
namespace Detail
{
constexpr std::uint64_t P1 = 11400714785074694791ULL;
constexpr std::uint64_t P2 = 14029467366897019727ULL;
constexpr std::uint64_t P3 = 1609587929392839161ULL;
constexpr std::uint64_t P4 = 9650029242287828579ULL;
constexpr std::uint64_t P5 = 2870177450012600261ULL;

inline std::uint64_t rotl(std::uint64_t x, int r)
{
  return (x << r) | (x >> (64 - r));
}

inline std::uint64_t read64(const unsigned char* p)
{
  std::uint64_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline std::uint32_t read32(const unsigned char* p)
{
  std::uint32_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline std::uint64_t round(std::uint64_t acc, std::uint64_t input)
{
  acc += input * P2;
  acc = rotl(acc, 31);
  return acc * P1;
}

inline std::uint64_t merge(std::uint64_t acc, std::uint64_t val)
{
  acc ^= round(0, val);
  return acc * P1 + P4;
}
}  // namespace Detail

// XXH64 of the bytes with seed 0. The byte order is that of the machine.
inline std::uint64_t xxh64(const void* theData, std::size_t theSize)
{
  using namespace Detail;

  const auto* p = static_cast<const unsigned char*>(theData);
  const auto* const end = p + theSize;
  std::uint64_t h = 0;

  if (theSize >= 32)
  {
    std::uint64_t v1 = P1 + P2;
    std::uint64_t v2 = P2;
    std::uint64_t v3 = 0;
    std::uint64_t v4 = 0 - P1;
    const auto* const limit = end - 32;
    while (p <= limit)
    {
      v1 = round(v1, read64(p));
      v2 = round(v2, read64(p + 8));
      v3 = round(v3, read64(p + 16));
      v4 = round(v4, read64(p + 24));
      p += 32;
    }

    h = rotl(v1, 1) + rotl(v2, 7) + rotl(v3, 12) + rotl(v4, 18);
    h = merge(h, v1);
    h = merge(h, v2);
    h = merge(h, v3);
    h = merge(h, v4);
  }
  else
    h = P5;

  h += static_cast<std::uint64_t>(theSize);

  while (p + 8 <= end)
  {
    h ^= round(0, read64(p));
    h = rotl(h, 27) * P1 + P4;
    p += 8;
  }
  if (p + 4 <= end)
  {
    h ^= static_cast<std::uint64_t>(read32(p)) * P1;
    h = rotl(h, 23) * P2 + P3;
    p += 4;
  }
  while (p < end)
  {
    h ^= static_cast<std::uint64_t>(*p) * P5;
    h = rotl(h, 11) * P1;
    ++p;
  }

  h ^= h >> 33;
  h *= P2;
  h ^= h >> 29;
  h *= P3;
  h ^= h >> 32;
  return h;
}

}  // namespace FastHash
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
