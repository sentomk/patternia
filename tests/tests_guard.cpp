#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

using namespace ptn;

namespace {

  struct Point {
    int x;
    int y;
  };

} // namespace

TEST(Guard, WildcardActsAsSingleValuePlaceholder) {
  int inside  = 6;
  int outside = 20;

  int inside_result = match(inside)
                      | on($[_ > 0 && _ < 10] >> 1, _ >> 0);
  int outside_result = match(outside)
                       | on($[_ > 0 && _ < 10] >> 1, _ >> 0);

  EXPECT_EQ(inside_result, 1);
  EXPECT_EQ(outside_result, 0);
}

TEST(Guard, WildcardPlaceholderSupportsArithmetic) {
  int value  = 5;
  int result = match(value) | on($[_ * _ == 25] >> 1, _ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(Guard, WildcardPlaceholderSupportsAllBinaryOperators) {
  int value  = 5;
  int result = match(value)
               | on($[(_ + 1 == 6) && (_ - 1 == 4) && (_ * 2 == 10)
                      && (_ / 5 == 1) && (_ % 2 == 1) && (_ != 4)
                      && (_ < 6) && (_ <= 5) && (_ > 4) && (_ >= 5)
                      && (4 < _)]
                        >> 1,
                    $[_ == 0 || _ == 5] >> 2,
                    _ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(Guard, WildcardPatternKeepsItsValueTypeProperties) {
  using wildcard_t = std::decay_t<decltype(ptn::_)>;

  static_assert(std::is_empty_v<wildcard_t>);
  static_assert(std::is_trivially_copyable_v<wildcard_t>);
  static_assert(sizeof(wildcard_t) == 1);
}

TEST(Guard, MultiValueCallablePredicate) {
  Point point{2, 5};

  int result = match(point)
               | on($(has<&Point::x, &Point::y>)[([](int left,
                                                     int right) {
                      return left < right;
                    })] >> 1,
                    _ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(Guard, WildcardPlaceholderComposesWithCallablePredicate) {
  int  value  = 8;
  auto even   = [](auto current) { return current % 2 == 0; };
  int  result = match(value)
               | on(
                   $[_ > 5 && even] >>
                       [](int current) { return current; },
                   _ >> -1);

  EXPECT_EQ(result, 8);
}

TEST(Guard, WildcardPlaceholderCallableCanReject) {
  int  value  = 7;
  auto even   = [](auto current) { return current % 2 == 0; };
  int  result = match(value)
               | on(
                   $[_ > 5 && even] >>
                       [](int current) { return current; },
                   _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(GuardExpression, LessEqualGreaterEqual) {
  int  v = 5;
  auto r = ptn::match(v)
           | ptn::on(ptn::$[_ <= 5 && _ >= 5] >> 1, ptn::_ >> 0);
  EXPECT_EQ(r, 1);

  int  w  = 6;
  auto r2 = ptn::match(w)
            | ptn::on(ptn::$[_ <= 5] >> 1, ptn::_ >> 0);
  EXPECT_EQ(r2, 0);
}

TEST(Guard, ComposedGuardSkipsPredicateWhenInnerPatternRejects) {
  int  calls     = 0;
  auto guarded   = $(eq<>(5))[([&](int) {
    ++calls;
    return true;
  })];
  auto cases     = on(any(guarded, eq<>(7)) >> 1, _ >> 0);
  int  hit       = 5;
  int  other_hit = 7;
  int  miss      = 9;
  EXPECT_EQ(match(hit) | cases, 1);
  EXPECT_EQ(calls, 1);
  EXPECT_EQ(match(other_hit) | cases, 1);
  EXPECT_EQ(match(miss) | cases, 0);
  EXPECT_EQ(calls, 1);
}
