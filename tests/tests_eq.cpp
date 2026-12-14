#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

using namespace ptn::unqualified;

namespace eq_tests {
  struct Id {
    int                   value;
    friend constexpr bool operator==(Id a, Id b) {
      return a.value == b.value;
    }
  };

  // A function named like the internal lit in the namespace of the
  // value passed to eq<>(x). Argument-dependent lookup must not
  // reach it.
  constexpr int lit(Id) {
    return 0;
  }
} // namespace eq_tests

namespace {
  enum class Coin : std::uint8_t {
    Penny,
    Nickel,
    Dime
  };

  constexpr int classify(int n) {
    return ptn::match(n)
           | on(ptn::eq<0> >> 0, ptn::eq<1> >> 10, _ >> -1);
  }
} // namespace

TEST(Eq, ConstantIsTheStaticLiteralPattern) {
  static_assert(std::is_same_v<decltype(ptn::eq<1>),
                               decltype(ptn::detail::pat::val<1>)>);
  static_assert(
      std::is_same_v<decltype(ptn::eq<Coin::Dime>),
                     decltype(ptn::detail::pat::val<Coin::Dime>)>);
  static_assert(
      std::is_same_v<decltype(ptn::eq<'a'>),
                     decltype(ptn::detail::pat::val<'a'>)>);
}

TEST(Eq, RuntimeValueIsTheRuntimeLiteralPattern) {
  int threshold = 3;
  static_assert(
      std::is_same_v<decltype(ptn::eq<>(threshold)),
                     decltype(ptn::detail::pat::lit(threshold))>);
  static_assert(
      std::is_same_v<decltype(ptn::eq<>("quit")),
                     decltype(ptn::detail::pat::lit("quit"))>);
  static_assert(std::is_same_v<decltype(ptn::eq<>(std::string("a"))),
                               decltype(ptn::detail::pat::lit(
                                   std::string("a")))>);
}

TEST(Eq, RuntimeValueIgnoresUserLitFunctions) {
  const eq_tests::Id id{3};
  static_assert(std::is_same_v<decltype(ptn::eq<>(id)),
                               decltype(ptn::detail::pat::lit(id))>);
  auto r = ptn::match(eq_tests::Id{3})
           | on(ptn::eq<>(id) >> 1, _ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(Eq, MatchesConstants) {
  auto coin = [](Coin c) {
    return ptn::match(c)
           | on(ptn::eq<Coin::Penny> >> 1,
                ptn::eq<Coin::Nickel> >> 5,
                ptn::eq<Coin::Dime> >> 10,
                _ >> 0);
  };
  EXPECT_EQ(coin(Coin::Penny), 1);
  EXPECT_EQ(coin(Coin::Dime), 10);

  EXPECT_EQ(classify(0), 0);
  EXPECT_EQ(classify(1), 10);
  EXPECT_EQ(classify(9), -1);
}

TEST(Eq, MatchesRuntimeValues) {
  auto first = [](int n, int a, int b) {
    return ptn::match(n)
           | on(ptn::eq<>(a) >> 1, ptn::eq<>(b) >> 2, _ >> 0);
  };
  EXPECT_EQ(first(4, 4, 5), 1);
  EXPECT_EQ(first(5, 4, 5), 2);
  EXPECT_EQ(first(6, 4, 5), 0);

  std::string quit = "quit";
  auto        cmd  = [&](std::string_view s) {
    return ptn::match(s)
           | on(
               ptn::eq<>(quit) >> 1, ptn::eq<>("help") >> 2, _ >> 0);
  };
  EXPECT_EQ(cmd("quit"), 1);
  EXPECT_EQ(cmd("help"), 2);
  EXPECT_EQ(cmd("x"), 0);
}

TEST(Eq, CombinesWithOperatorsAndCombinators) {
  int  seven = 7;
  auto r     = [&](int n) {
    return ptn::match(n)
           | on((ptn::eq<1> || ptn::eq<2>) >> 1,
                ptn::any(ptn::eq<3>, ptn::eq<>(seven)) >> 2,
                (!ptn::eq<>(seven) && !ptn::eq<0>) >> 3,
                _ >> 0);
  };
  EXPECT_EQ(r(2), 1);
  EXPECT_EQ(r(7), 2);
  EXPECT_EQ(r(5), 3);
  EXPECT_EQ(r(0), 0);
}

TEST(Eq, InsideOtherPatterns) {
  using Value = std::variant<int, std::string>;
  auto kind   = [](const Value &v) {
    return ptn::match(v)
           | on(ptn::is<int>(ptn::eq<0>) >> 0,
                ptn::is<std::string>(ptn::eq<>("")) >> 1,
                _ >> 2);
  };
  EXPECT_EQ(kind(0), 0);
  EXPECT_EQ(kind(std::string()), 1);
  EXPECT_EQ(kind(3), 2);

  auto second = [](const std::pair<int, int> &p) {
    return ptn::match(p)
           | on(
               ptn::tup(ptn::eq<0>, $) >> [](int y) { return y; },
               _ >> -1);
  };
  EXPECT_EQ(second({0, 9}), 9);
  EXPECT_EQ(second({1, 9}), -1);

  auto present = [](std::optional<int> o) {
    return ptn::match(o) | on(ptn::some(ptn::eq<1>) >> 1, _ >> 0);
  };
  EXPECT_EQ(present(1), 1);
  EXPECT_EQ(present(2), 0);
}

TEST(Eq, CoversBoolWithoutFallback) {
  auto text = [](bool b) {
    return ptn::match(b)
           | on(ptn::eq<true> >> "yes", ptn::eq<false> >> "no");
  };
  EXPECT_STREQ(text(true), "yes");
  EXPECT_STREQ(text(false), "no");
}

TEST(Eq, ConstantEvaluation) {
  static_assert(classify(0) == 0);
  static_assert(classify(1) == 10);
  static_assert(classify(5) == -1);
  auto cached = [](int n) {
    return ptn::match(n)
           | PTN_ON(ptn::eq<1> >> 1, ptn::eq<2> >> 2, _ >> 0);
  };
  EXPECT_EQ(cached(2), 2);
  EXPECT_EQ(cached(3), 0);
}

// The parentheses of eq hold a subpattern, as for is<T>(p).
TEST(EqSubpattern, RuntimeFormTakesAnySubpattern) {
  // A pattern stays as it is; a plain value is compared.
  using guard_t = decltype(_[_ > 3]);
  static_assert(
      std::is_same_v<decltype(ptn::eq<>(_[_ > 3])), guard_t>);
  auto r = [](int n) {
    return ptn::match(n)
           | on(ptn::eq<>(_[_ > 3]) >> 1, ptn::eq<>(0) >> 2, _ >> 0);
  };
  EXPECT_EQ(r(5), 1);
  EXPECT_EQ(r(0), 2);
  EXPECT_EQ(r(2), 0);
}

TEST(EqSubpattern, ConstantWithSubpatternBindsAndGuards) {
  auto r = [](int n) {
    return ptn::match(n)
           | on(
               ptn::eq<7>($[_ > 100]) >> [](int v) { return v; },
               ptn::eq<7>($) >> [](int v) { return v * 10; },
               ptn::eq<8>(ptn::any(8, 9)) >> 8,
               _ >> -1);
  };
  EXPECT_EQ(r(7), 70);
  EXPECT_EQ(r(8), 8);
  EXPECT_EQ(r(9), -1);

  using pattern_t = decltype(ptn::eq<7>($));
  static_assert(
      ptn::detail::pat::traits::is_binding_pattern_v<pattern_t>);
  static_assert(
      std::is_same_v<
          ptn::detail::pat::base::binding_args_t<pattern_t, int>,
          std::tuple<const int &>>);
  static_assert(!ptn::detail::pat::traits::is_binding_pattern_v<
                decltype(ptn::eq<7>(_))>);
}

TEST(EqSubpattern, CoversWhenTheSubpatternIsTotal) {
  auto text = [](bool b) {
    return ptn::match(b)
           | on(
               ptn::eq<true>($) >> [](bool) { return "yes"; },
               ptn::eq<false>(_) >> "no");
  };
  EXPECT_STREQ(text(true), "yes");
  EXPECT_STREQ(text(false), "no");
}

TEST(EqSubpattern, OwnedSubjectMovesOnlyAfterTheConstantMatches) {
  auto r = [](std::string s) {
    return ptn::match(std::move(s))
           | on(
               ptn::eq<>(std::string("x")) >> std::string("x"),
               ptn::eq<>($[_ != ""]) >>
                   [](std::string v) {
                     v += "!"; // owns the moved-in subject
                     return v;
                   },
               _ >> std::string("empty"));
  };
  EXPECT_EQ(r("x"), "x");
  EXPECT_EQ(r("ab"), "ab!");
  EXPECT_EQ(r(""), "empty");

  auto first = [](std::unique_ptr<int> p) {
    return ptn::match(std::move(p))
           | on(
               ptn::eq<nullptr>(_) >> -1,
               $ >> [](std::unique_ptr<int> q) { return *q; });
  };
  EXPECT_EQ(first(nullptr), -1);
  EXPECT_EQ(first(std::make_unique<int>(4)), 4);
}

TEST(EqSubpattern, EmptyParenthesesAndConstantEvaluation) {
  static_assert(std::is_same_v<decltype(ptn::eq<1>()),
                               std::decay_t<decltype(ptn::eq<1>)>>);
  constexpr auto twice = [](int n) {
    return ptn::match(n)
           | on(
               ptn::eq<3>($) >> [](int v) { return v * 2; },
               ptn::eq<4>() >> 4,
               _ >> 0);
  };
  static_assert(twice(3) == 6);
  static_assert(twice(4) == 4);
  static_assert(twice(5) == 0);
}
