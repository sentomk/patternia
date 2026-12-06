// rng and its range mode tags are deprecated in v0.10 and removed in
// v1.0. Their tests stay until removal; this file alone is built
// without the deprecation warning (see tests/CMakeLists.txt), and
// compile_fail/rng_deprecated.cpp checks that the warning fires.

#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

using namespace ptn;

TEST(RngDeprecated, RangeHelperModes) {
  int boundary = 10;

  int closed_result = ptn::match(boundary)
                      | ptn::on(ptn::$[ptn::rng(0, 10)] >> 1,
                                ptn::_ >> 0);

  int open_result = ptn::match(boundary)
                    | ptn::on(
                        ptn::$[ptn::rng(0, 10, ptn::pat::mod::open)]
                            >> 1,
                        ptn::_ >> 0);

  EXPECT_EQ(closed_result, 1);
  EXPECT_EQ(open_result, 0);
}

TEST(RngDeprecated, HalfOpenRangeEndpointsAndOutsideValues) {
  using namespace ptn::pat::mod;
  auto left_open  = on($[rng(0, 10, open_closed)] >> 1, _ >> 0);
  auto right_open = on($[rng(0, 10, closed_open)] >> 1, _ >> 0);
  for (int value : {-1, 0, 1, 9, 10, 11}) {
    EXPECT_EQ(match(value) | left_open, value > 0 && value <= 10);
    EXPECT_EQ(match(value) | right_open, value >= 0 && value < 10);
  }
}

TEST(RngDeprecated, RangePredicatesUseBoundValue) {
  int n = 4;
  EXPECT_TRUE(match(n) | on($ >> rng(1, 5)));
  n = 6;
  EXPECT_FALSE(match(n) | on($ >> rng(1, 5)));
}
