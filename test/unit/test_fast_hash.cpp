// Unit tests for the XXH64 implementation used for hashing grid values

#define BOOST_TEST_MODULE FastHashTest
#include "FastHash.h"
#include <boost/test/unit_test.hpp>
#include <cstring>
#include <vector>

using SmartMet::Plugin::Dali::FastHash::xxh64;

namespace
{
std::uint64_t h(const char* s)
{
  return xxh64(s, std::strlen(s));
}
}  // namespace

BOOST_AUTO_TEST_CASE(reference_values)
{
  // Values of the reference implementation (libxxhash XXH64 with seed 0), covering the
  // tail paths and the 32 byte stripes
  BOOST_CHECK_EQUAL(h(""), 0xef46db3751d8e999ULL);
  BOOST_CHECK_EQUAL(h("a"), 0xd24ec4f1a98c6e5bULL);
  BOOST_CHECK_EQUAL(h("abc"), 0x44bc2cf5ad770999ULL);
  BOOST_CHECK_EQUAL(h("0123456789abcdef0123456789abcdef0123456789"), 0xa76190c3acf08a1cULL);
}

BOOST_AUTO_TEST_CASE(every_value_matters)
{
  std::vector<float> values(1000, 1.0F);
  const auto h0 = xxh64(values.data(), values.size() * sizeof(float));
  for (std::size_t i : {std::size_t(0), std::size_t(499), std::size_t(999)})
  {
    auto changed = values;
    changed[i] = 2.0F;
    BOOST_CHECK_NE(h0, xxh64(changed.data(), changed.size() * sizeof(float)));
  }
}
