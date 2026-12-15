#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <string>
#include <utility>
#include <variant>

using namespace ptn;

namespace {
  struct Circle {
    double r;
  };
  struct Square {
    double s;
  };
  struct Triangle {
    double b;
    double h;
  };
  using Shape = std::variant<Circle, Square, Triangle>;

  struct Point {
    int x;
    int y;
  };

  // Copying it throws, which leaves a variant
  // valueless_by_exception.
  struct Thrower {
    Thrower() = default;
    Thrower(const Thrower &) {
      throw std::runtime_error("copy");
    }
    Thrower &operator=(const Thrower &) = default;
  };

  std::variant<int, Thrower> valueless() {
    std::variant<int, Thrower> v = 1;
    try {
      Thrower t;
      v = t;
    } catch (const std::runtime_error &) {
      // The failed copy left `v` without a value.
      return v;
    }
    return v;
  }

  double area(const Shape &s) {
    return match(s)
           | on(
               is<Circle> >>
                   [](const Circle &c) { return c.r * c.r; },
               is<Square> >>
                   [](const Square &q) { return q.s * q.s; },
               is<Triangle> >>
                   [](const Triangle &t) { return t.b * t.h / 2; });
  }

  int truth(bool b) {
    return match(b) | on(eq<true> >> 1, eq<false> >> 0);
  }
} // namespace

TEST(Exhaustiveness, VariantByTypeNeedsNoFallback) {
  EXPECT_DOUBLE_EQ(area(Circle{2}), 4);
  EXPECT_DOUBLE_EQ(area(Square{3}), 9);
  EXPECT_DOUBLE_EQ(area(Triangle{2, 3}), 3);
}

TEST(Exhaustiveness, VariantByIndexAndBinding) {
  auto index = [](const Shape &s) {
    return match(s)
           | on(
               alt<0> >> 0,
               $(alt<1>) >> [](const Square &) { return 1; },
               $(is<Triangle>) >>
                   [](const Triangle &) { return 2; });
  };
  EXPECT_EQ(index(Circle{}), 0);
  EXPECT_EQ(index(Square{}), 1);
  EXPECT_EQ(index(Triangle{}), 2);
}

TEST(Exhaustiveness, CombinatorsCoverTheUnionOfTheirOperands) {
  auto round = [](const Shape &s) {
    return match(s)
           | on(is<Circle> >> true,
                (is<Square> || is<Triangle>) >> false);
  };
  auto any_form = [](const Shape &s) {
    return match(s)
           | on(any(is<Circle>, is<Square>) >> 1, is<Triangle> >> 2);
  };
  EXPECT_TRUE(round(Circle{}));
  EXPECT_FALSE(round(Triangle{}));
  EXPECT_EQ(any_form(Square{}), 1);
  EXPECT_EQ(any_form(Triangle{}), 2);
}

TEST(Exhaustiveness, TotalSubpatternsCover) {
  using Value         = std::variant<int, Point>;
  constexpr auto pt   = has<&Point::x, &Point::y>;
  auto           kind = [&](const Value &v) {
    return match(v)
           | on(
               is<int>($) >> [](int i) { return i; },
               is<Point>(pt(_, _)) >> 100);
  };
  auto members = [&](const Value &v) {
    return match(v)
           | on(
               is<int>(_) >> 0,
               is<Point>(pt($, $)) >>
                   [](int x, int y) { return x + y; });
  };
  EXPECT_EQ(kind(7), 7);
  EXPECT_EQ(kind(Point{1, 2}), 100);
  EXPECT_EQ(members(Point{1, 2}), 3);
}

TEST(Exhaustiveness, Bool) {
  EXPECT_EQ(truth(true), 1);
  EXPECT_EQ(truth(false), 0);
  bool flag = true;
  EXPECT_STREQ(
      match(flag) | on(eq<false> >> "off", eq<true> >> "on"), "on");
}

TEST(Exhaustiveness, TotalLastCaseCompletesAnySubject) {
  constexpr auto pt = has<&Point::x, &Point::y>;
  auto           r  = match(Point{3, 4})
           | on(
               pt(0, 0) >> 0,
               pt($, $) >> [](int x, int y) { return x * y; });
  EXPECT_EQ(r, 12);
}

TEST(Exhaustiveness, TrailingFallbackStaysAllowed) {
  auto r = match(Shape{Square{}})
           | on(is<Circle> >> 1,
                is<Square> >> 2,
                is<Triangle> >> 3,
                _ >> 0);
  EXPECT_EQ(r, 2);
}

TEST(Exhaustiveness, ExplicitResultAndCachedPacks) {
  auto explicit_result = [](const Shape &s) {
    return match<long>(s)
           | on(is<Circle> >> 1, is<Square> >> 2, is<Triangle> >> 3);
  };
  auto cached = [](const Shape &s) {
    return match(s)
           | PTN_ON(
               is<Circle> >> 1, is<Square> >> 2, is<Triangle> >> 3);
  };
  EXPECT_EQ(explicit_result(Triangle{}), 3L);
  EXPECT_EQ(cached(Circle{}), 1);
}

TEST(Exhaustiveness, OwnedSubject) {
  auto take = [](std::variant<std::string, int> v) {
    return match(std::move(v))
           | on(
               is<std::string> >>
                   [](std::string &&s) {
                     std::string owned = std::move(s);
                     return owned.size();
                   },
               is<int> >>
                   [](int i) {
                     return static_cast<std::size_t>(i);
                   });
  };
  EXPECT_EQ(take(std::string("abc")), 3u);
  EXPECT_EQ(take(5), 5u);
}

TEST(Exhaustiveness, ValuelessVariantThrowsLikeVisit) {
  auto v = valueless();
  ASSERT_TRUE(v.valueless_by_exception());
  EXPECT_THROW(static_cast<void>(
                   match(v) | on(is<int> >> 1, is<Thrower> >> 2)),
               std::bad_variant_access);
  // As an element of several subjects too.
  EXPECT_THROW(static_cast<void>(match(v, true)
                                 | on(tup(is<int>, _) >> 1,
                                      tup(is<Thrower>, _) >> 2)),
               std::bad_variant_access);
  EXPECT_THROW(
      static_cast<void>(match(std::move(v))
                        | on(is<int> >> 1, is<Thrower> >> 2)),
      std::bad_variant_access);
}

TEST(Exhaustiveness, ValuelessVariantStillReachesAFallback) {
  auto v = valueless();
  EXPECT_EQ(match(v) | on(is<int> >> 1, is<Thrower> >> 2, _ >> 3),
            3);
}

TEST(Exhaustiveness, OverlappingCasesThatStayReachableCompile) {
  using Value = std::variant<int, std::string>;
  auto r      = [](const Value &v) {
    return match(v)
           | on(is<int>($[_ > 0]) >> 1, // a guard covers nothing
                is<int>(0) >> 2,        // the guard left 0 open
                is<int> >> 3,
                is<std::string> >> 4,
                _ >> 5); // a trailing `_` after a complete list
  };
  EXPECT_EQ(r(7), 1);
  EXPECT_EQ(r(0), 2);
  EXPECT_EQ(r(-1), 3);
  EXPECT_EQ(r(std::string("s")), 4);

  auto o = [](std::optional<int> x) {
    return match(x) | on(some(0) >> 1, some >> 2, none >> 3);
  };
  EXPECT_EQ(o(0), 1);
  EXPECT_EQ(o(4), 2);
  EXPECT_EQ(o(std::nullopt), 3);
}

namespace enum_tests {
  enum class Coin : std::uint8_t {
    Penny,
    Nickel = 5,
    Dime   = 10,
    Alias  = 5
  };
  enum Small : signed char {
    Low = -3
  };
} // namespace enum_tests

TEST(Exhaustiveness, OneByteEnumerationsAreListed) {
  namespace en = ptn::detail::core::common::detail::enums;
  using enum_tests::Coin;
  static_assert(en::count_v<Coin>
                == 3); // Alias shares Nickel's value
  static_assert(en::at_v<Coin, 1> == Coin::Nickel);
  static_assert(en::at_v<enum_tests::Small, 0> == enum_tests::Low);
  static_assert(!en::is_listed_v<std::errc>); // int-sized
  static_assert(!en::is_listed_v<std::byte>); // no enumerators
}

TEST(Exhaustiveness, EnumerationNeedsNoFallback) {
  using enum_tests::Coin;
  auto cents = [](Coin c) {
    return match(c)
           | on(eq<Coin::Penny> >> 1,
                (eq<Coin::Nickel> || eq<Coin::Dime>) >> 5);
  };
  EXPECT_EQ(cents(Coin::Penny), 1);
  EXPECT_EQ(cents(Coin::Alias), 5);
  EXPECT_EQ(cents(Coin::Dime), 5);
}

#if (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L)                  \
    || __cplusplus >= 202002L
namespace exhaustiveness_tests {
  // Compares with bool but does not convert to it.
  struct BoolTag {
    int                   on;
    friend constexpr bool operator==(BoolTag, BoolTag) = default;
    friend constexpr bool operator==(BoolTag t, bool b) {
      return (t.on != 0) == b;
    }
  };
} // namespace exhaustiveness_tests

using exhaustiveness_tests::BoolTag;

TEST(Exhaustiveness,
     NonBoolLiteralOnBoolWithFallbackCompilesAsBefore) {
  // A list with a fallback is not analysed, so a literal the
  // analysis cannot read as bool keeps compiling.
  auto wrapped = [](bool b) {
    return match(b) | on(any(eq<BoolTag{1}>) >> 1, _ >> 0);
  };
  auto plain = [](bool b) {
    return match(b) | on(eq<BoolTag{1}> >> 1, _ >> 0);
  };
  EXPECT_EQ(wrapped(true), 1);
  EXPECT_EQ(wrapped(false), 0);
  EXPECT_EQ(plain(true), 1);
}

TEST(Exhaustiveness, NonBoolLiteralDoesNotCoverABoolValue) {
  auto r = [](bool b) {
    return match(b)
           | on(any(eq<BoolTag{1}>, eq<true>) >> 1, eq<false> >> 0);
  };
  EXPECT_EQ(r(true), 1);
  EXPECT_EQ(r(false), 0);
}
#endif
