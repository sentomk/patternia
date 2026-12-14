// eq<V> with string and class-type constants, available in C++20.
// In a C++17 build this file compiles to no tests.

#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#if PTN_DETAIL_CXX20_EQ

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

using namespace ptn::unqualified;

namespace {
  struct Rgb {
    int  r;
    int  g;
    int  b;
    bool operator==(const Rgb &) const = default;
  };

  constexpr int command(std::string_view s) {
    return ptn::match(s)
           | on(ptn::eq<"quit"> >> 1, ptn::eq<"help"> >> 2, _ >> 0);
  }
} // namespace

TEST(EqCxx20, NonStringConstantsAreTheSamePatternsAsInCxx17) {
  using ptn::detail::pat::detail::static_literal_pattern;
  static_assert(std::is_same_v<std::decay_t<decltype(ptn::eq<1>)>,
                               static_literal_pattern<1>>);
  static_assert(std::is_same_v<std::decay_t<decltype(ptn::eq<'a'>)>,
                               static_literal_pattern<'a'>>);
  int  t = 3;
  auto r = ptn::match(3) | on(ptn::eq<>(t) >> 1, _ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(EqCxx20, StringConstantsMatchStringLikeSubjects) {
  EXPECT_EQ(command("quit"), 1);
  EXPECT_EQ(command("help"), 2);
  EXPECT_EQ(command("he"), 0);

  auto owned = ptn::match(std::string("help"))
               | on(ptn::eq<"quit"> >> 1,
                    ptn::eq<"help"> >> 2,
                    _ >> 0);
  EXPECT_EQ(owned, 2);

  const char *c_str = "quit";
  auto raw = ptn::match(c_str) | on(ptn::eq<"quit"> >> 1, _ >> 0);
  EXPECT_EQ(raw, 1);

  // The terminator is not part of the constant.
  auto empty = ptn::match(std::string())
               | on(ptn::eq<""> >> 1, _ >> 0);
  EXPECT_EQ(empty, 1);
}

TEST(EqCxx20, OtherCharacterTypes) {
  auto wide = ptn::match(std::wstring(L"hi"))
              | on(ptn::eq<L"hi"> >> 1, _ >> 0);
  auto utf8 = ptn::match(std::u8string(u8"été"))
              | on(ptn::eq<u8"été"> >> 1, _ >> 0);
  EXPECT_EQ(wide, 1);
  EXPECT_EQ(utf8, 1);
}

TEST(EqCxx20, StringConstantsComposeLikeOtherPatterns) {
  auto r = [](std::string_view s) {
    return ptn::match(s)
           | on(
               ptn::any(ptn::eq<"y">, ptn::eq<"yes">) >> 1,
               ptn::eq<"n">() >> 2,
               ptn::eq<"no">($) >>
                   [](std::string_view v) {
                     return static_cast<int>(v.size()) * 10;
                   },
               (!ptn::eq<"?">) >> 3,
               _ >> 0);
  };
  EXPECT_EQ(r("yes"), 1);
  EXPECT_EQ(r("n"), 2);
  EXPECT_EQ(r("no"), 20);
  EXPECT_EQ(r("maybe"), 3);
  EXPECT_EQ(r("?"), 0);

  using pair_t = std::pair<std::string, int>;
  auto value   = [](const pair_t &p) {
    return ptn::match(p)
           | on(
               ptn::tup(ptn::eq<"x">, $) >> [](int v) { return v; },
               _ >> -1);
  };
  EXPECT_EQ(value({"x", 4}), 4);
  EXPECT_EQ(value({"y", 4}), -1);

  auto present = ptn::match(std::optional<std::string>("on"))
                 | on(ptn::some(ptn::eq<"on">) >> 1, _ >> 0);
  EXPECT_EQ(present, 1);
}

TEST(EqCxx20, OwnedStringMovesOnlyAfterTheConstantMatches) {
  auto take = [](std::string s) {
    return ptn::match(std::move(s))
           | on(
               ptn::eq<"keep">($) >>
                   [](std::string v) {
                     v += "!"; // owns the moved-in subject
                     return v;
                   },
               _ >> std::string("other"));
  };
  EXPECT_EQ(take("keep"), "keep!");
  EXPECT_EQ(take("drop"), "other");
}

TEST(EqCxx20, StringConstantsUseTheLiteralPlan) {
  namespace detail = ptn::detail::core::common::detail;
  auto cases       = on(ptn::eq<"get"> >> 1,
                  ptn::eq<"set"> >> 2,
                  ptn::eq<>("del") >> 3,
                  ptn::eq<"get"> >> 4,
                  _ >> 0);
  using tuple_t    = decltype(cases)::tuple_type;
  static_assert(
      detail::dispatch_plan<std::string_view, tuple_t>::kind
      == detail::dispatch_plan_kind::literal_linear);
  static_assert(detail::dispatch_plan<std::string, tuple_t>::kind
                == detail::dispatch_plan_kind::literal_linear);
  EXPECT_EQ(ptn::match(std::string_view("get")) | cases, 1);
  EXPECT_EQ(ptn::match(std::string("del")) | cases, 3);
  EXPECT_EQ(ptn::match(std::string_view("ge")) | cases, 0);

  auto wide = on(ptn::eq<L"a"> >> 1, ptn::eq<L"bc"> >> 2, _ >> 0);
  static_assert(
      detail::dispatch_plan<std::wstring,
                            decltype(wide)::tuple_type>::kind
      == detail::dispatch_plan_kind::literal_linear);
  EXPECT_EQ(ptn::match(std::wstring(L"bc")) | wide, 2);
}

TEST(EqCxx20, ClassTypeConstants) {
  auto name = [](Rgb c) {
    return ptn::match(c)
           | on(ptn::eq<Rgb{255, 0, 0}> >> "red",
                ptn::eq<Rgb{0, 0, 0}> >> "black",
                _ >> "other");
  };
  EXPECT_STREQ(name({255, 0, 0}), "red");
  EXPECT_STREQ(name({0, 0, 0}), "black");
  EXPECT_STREQ(name({1, 2, 3}), "other");
}

TEST(EqCxx20, ConstantEvaluation) {
  static_assert(command("quit") == 1);
  static_assert(command("help") == 2);
  static_assert(command("") == 0);
}

#endif
