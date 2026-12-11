#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

using namespace ptn;

namespace {
  struct Point {
    int x;
    int y;
  };

  constexpr auto pt = has<&Point::x, &Point::y>;

  bool is_prime(int n) {
    if (n < 2)
      return false;
    for (int d = 2; d * d <= n; ++d)
      if (n % d == 0)
        return false;
    return true;
  }
} // namespace

TEST(WildcardGuard, ExpressionAndCallableConditions) {
  auto classify = [](int n) {
    return match(n) | on(_[is_prime] >> 1, _[_ > 100] >> 2, _ >> 0);
  };
  EXPECT_EQ(classify(7), 1);
  EXPECT_EQ(classify(200), 2);
  EXPECT_EQ(classify(8), 0);
}

TEST(WildcardGuard, HandlerReceivesTheNarrowedValue) {
  auto half = [](int n) {
    return match(n)
           | on(
               _[_ % 2 == 0] >> [](int v) { return v / 2; },
               _ >> -1);
  };
  EXPECT_EQ(half(8), 4);
  EXPECT_EQ(half(7), -1);
}

TEST(WildcardGuard, MemberPositionBindsNothing) {
  auto prime_x = [](const Point &p) {
    return match(p)
           | on(
               pt(_[is_prime], 0) >>
                   [](const Point &q) { return q.x; },
               _ >> -1);
  };
  EXPECT_EQ(prime_x({3, 0}), 3);
  EXPECT_EQ(prime_x({4, 0}), -1);
  EXPECT_EQ(prime_x({3, 1}), -1);
}

TEST(WildcardGuard, ElementPositionBindsNothing) {
  auto second = [](const std::pair<int, int> &p) {
    return match(p)
           | on(
               tup(_[_ > 0], $) >> [](int s) { return s; }, _ >> -1);
  };
  EXPECT_EQ(second({1, 9}), 9);
  EXPECT_EQ(second({0, 9}), -1);
}

TEST(WildcardGuard, InsideCombinatorsAndOtherPatterns) {
  auto combos = [](int n) {
    return match(n)
           | on(any(_[is_prime], 1) >> 1, (!_[_ > 0]) >> 2, _ >> 0);
  };
  EXPECT_EQ(combos(7), 1);
  EXPECT_EQ(combos(1), 1);
  EXPECT_EQ(combos(-3), 2);
  EXPECT_EQ(combos(4), 0);

  auto present = [](const std::optional<int> &o) {
    return match(o)
           | on(
               some(_[is_prime]) >> [](int v) { return v; },
               some >> 0,
               none >> -1);
  };
  EXPECT_EQ(present(5), 5);
  EXPECT_EQ(present(4), 0);
  EXPECT_EQ(present(std::nullopt), -1);

  using Value = std::variant<int, Point>;
  auto alt    = [](const Value &v) {
    return match(v)
           | on(is<Point>(pt(_, _[_ < 0])) >> 1,
                is<int>(_[_ > 0]) >> 2,
                _ >> 0);
  };
  EXPECT_EQ(alt(Point{1, -1}), 1);
  EXPECT_EQ(alt(5), 2);
  EXPECT_EQ(alt(-5), 0);
}

TEST(WildcardGuard, BindsNothingAndIsNotAFallback) {
  using guard_t = decltype(_[_ > 0]);
  static_assert(
      !ptn::detail::pat::traits::is_binding_pattern_v<guard_t>);
  static_assert(std::is_same_v<
                ptn::detail::pat::base::binding_args_t<guard_t, int>,
                std::tuple<>>);
  static_assert(
      !ptn::detail::core::traits::is_pattern_fallback_v<guard_t>);
}

TEST(WildcardGuard, OwnedSubjectIsOnlyObserved) {
  auto take = [](std::unique_ptr<int> p) {
    return match(std::move(p))
           | on(
               _[([](const std::unique_ptr<int> &q) {
                 return q && *q > 3;
               })] >>
                   [](std::unique_ptr<int> q) { return *q; },
               _ >> -1);
  };
  EXPECT_EQ(take(std::make_unique<int>(5)), 5);
  EXPECT_EQ(take(std::make_unique<int>(1)), -1);
}
