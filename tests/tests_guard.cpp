#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <optional>
#include <utility>
#include <variant>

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

namespace guard_constexpr {
  struct Pair {
    int a;
    int b;
  };

  constexpr bool positive(int v) {
    return v > 0;
  }

  // Every guard spelling, evaluated as a constant expression.
  constexpr int expression(int n) {
    return match(n)
           | on(
               $[_ > 0 && _ < 10] >> [](int v) { return v; },
               _ >> 0);
  }
  constexpr int wildcard(int n) {
    return match(n) | on(_[_ > 0] >> 1, _[positive] >> 2, _ >> 0);
  }
  constexpr int callable(int n) {
    return match(n)
           | on($[([](int v) { return v > 0; })] >> 1, _ >> 0);
  }
  constexpr int chained(int n) {
    return match(n)
           | on($[_ > 0][_ < 10] >> [](int v) { return v; }, _ >> 0);
  }
  constexpr int members(int n) {
    constexpr auto pair = has<&Pair::a, &Pair::b>;
    return match(Pair{n, 1})
           | on(
               pair($, $)[([](int a, int b) { return a > b; })] >> 1,
               pair($[_ < 0], _) >> 2,
               _ >> 0);
  }
  constexpr int nested(int n) {
    return match(std::variant<int, long>(n))
           | on(
               is<int>($[_ > 0]) >> [](int v) { return v; }, _ >> 0);
  }
  constexpr int optional(int n) {
    return match(std::optional<int>(n))
           | on(some($[_ > 0]) >> [](int v) { return v; }, _ >> 0);
  }
  // Not trivially copyable, so the owned path really moves it.
  struct Box {
    int v;
    constexpr explicit Box(int x) : v(x) {
    }
    constexpr Box(const Box &other) : v(other.v) {
    }
    constexpr Box(Box &&other) noexcept : v(other.v) {
      other.v = 0;
    }
    Box &operator=(const Box &) = delete;
    Box &operator=(Box &&)      = delete;
    ~Box()                      = default;
  };

  constexpr int owned(int n) {
    Box box(n);
    return match(std::move(box))
           | on(
               $[([](const Box &b) { return b.v > 0; })] >>
                   [](Box &&b) {
                     const Box taken = std::move(b);
                     return taken.v;
                   },
               _ >> 0);
  }
} // namespace guard_constexpr

TEST(Guard, GuardedMatchesAreConstantExpressions) {
  using namespace guard_constexpr;
  static_assert(expression(5) == 5 && expression(50) == 0);
  static_assert(wildcard(5) == 1 && wildcard(-5) == 0);
  static_assert(callable(5) == 1 && callable(-5) == 0);
  static_assert(chained(5) == 5 && chained(50) == 0);
  static_assert(members(5) == 1 && members(-5) == 2
                && members(0) == 0);
  static_assert(nested(5) == 5 && nested(-5) == 0);
  static_assert(optional(5) == 5 && optional(-5) == 0);
  static_assert(owned(5) == 5 && owned(-5) == 0);
  EXPECT_EQ(expression(3), 3);
}
