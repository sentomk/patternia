#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

using namespace ptn::unqualified;

namespace {
  constexpr const char *fizzbuzz(int i) {
    return ptn::match(i % 3, i % 5)
           | on(ptn::tup(0, 0) >> "fizzbuzz",
                ptn::tup(0, _) >> "fizz",
                ptn::tup(_, 0) >> "buzz",
                _ >> "number");
  }
} // namespace

TEST(MatchMultiple, MatchesEachSubjectInOrder) {
  EXPECT_STREQ(fizzbuzz(15), "fizzbuzz");
  EXPECT_STREQ(fizzbuzz(9), "fizz");
  EXPECT_STREQ(fizzbuzz(10), "buzz");
  EXPECT_STREQ(fizzbuzz(7), "number");
  static_assert(fizzbuzz(30)[0] == 'f'); // constant evaluation
}

TEST(MatchMultiple, LvaluesAreBorrowed) {
  int         n    = 1;
  std::string s    = "x";
  auto        same = ptn::match(n, s)
              | on(ptn::tup($, $) >> [&](auto &&a, auto &&b) {
                  static_assert(
                      std::is_same_v<decltype(a), const int &>);
                  static_assert(std::is_same_v<decltype(b),
                                               const std::string &>);
                  return &a == &n && &b == &s;
                });
  EXPECT_TRUE(same);
  // A handler taking the string by value copies it.
  auto size = ptn::match(n, s)
              | on(ptn::tup(_, $) >> [](std::string copy) {
                  copy += "!"; // a copy of the caller's string
                  return copy.size();
                });
  EXPECT_EQ(size, 2U);
  EXPECT_EQ(s, "x");
}

TEST(MatchMultiple, RvaluesAreOwnedAndMoveOnlyOnceSelected) {
  auto p = std::make_unique<int>(4);
  int  r = ptn::match(std::move(p), 2)
          | on(
              ptn::tup($, 1) >>
                  [](std::unique_ptr<int> q) { return *q + 100; },
              ptn::tup($, 2) >>
                  [](std::unique_ptr<int> q) { return *q; },
              _ >> -1);
  EXPECT_EQ(r, 4);
  // The selected case moved the element out; checked on purpose.
  // NOLINTNEXTLINE(bugprone-use-after-move)
  EXPECT_EQ(p, nullptr);

  std::string kept  = "kept";
  auto        mixed = ptn::match(kept, std::make_unique<int>(3))
               | on(ptn::tup($, $) >> [](const std::string   &k,
                                         std::unique_ptr<int> q) {
                   return static_cast<int>(k.size()) + *q;
                 });
  EXPECT_EQ(mixed, 7);
  EXPECT_EQ(kept, "kept");
}

TEST(MatchMultiple, NestedPatternsGuardsAndCombinators) {
  using Value = std::variant<int, std::string>;
  auto r      = [](const Value &v, std::optional<int> o) {
    return ptn::match(v, o)
           | on(
               ptn::tup(ptn::is<int>($),
                        ptn::some(
                            $))[([](int a, int b) { return a < b; })]
                   >> [](int a, int b) { return a + b; },
               ptn::tup(ptn::is<std::string>, ptn::none) >> -1,
               ptn::tup(ptn::any(ptn::is<int>, ptn::is<std::string>),
                        0)
                   >> -2,
               _ >> -3); // a guard or value covers nothing
  };
  EXPECT_EQ(r(1, 5), 6);
  EXPECT_EQ(r(std::string("s"), std::nullopt), -1);
  EXPECT_EQ(r(9, 0), -2);
  EXPECT_EQ(r(9, 5), -3);
}

TEST(MatchMultiple, ResultTypeCachedPacksAndThreeSubjects) {
  auto sum = ptn::match<long>(1, 2, 3)
             | on(ptn::tup($, $, $) >>
                  [](int a, int b, int c) { return a + b + c; });
  static_assert(std::is_same_v<decltype(sum), long>);
  EXPECT_EQ(sum, 6L);

  auto cached = [](int a, int b) {
    return ptn::match(a, b)
           | PTN_ON(
               ptn::tup(0, $) >> [](int y) { return y; }, _ >> -1);
  };
  EXPECT_EQ(cached(0, 7), 7);
  EXPECT_EQ(cached(1, 7), -1);

  // A last case that matches every value completes the match.
  auto whole = ptn::match(1, 2)
               | on(ptn::tup(0, 0) >> 0, ptn::tup(_, _) >> 1);
  EXPECT_EQ(whole, 1);
}

namespace {
  enum class Light : unsigned char {
    Red,
    Amber,
    Green
  };

  // Complete without `_`: the cases cover every combination.
  constexpr int either(bool a, bool b) {
    return ptn::match(a, b)
           | on(ptn::tup(ptn::eq<true>, _) >> 1,
                ptn::tup(_, ptn::eq<true>) >> 2,
                ptn::tup(ptn::eq<false>, ptn::eq<false>) >> 3);
  }
  static_assert(either(true, true) == 1 && either(false, true) == 2
                && either(false, false) == 3);

  // $(...) and all(...) of tup(...) cover what their tup(...) do.
  constexpr int whole(bool a, bool b) {
    return ptn::match(a, b)
           | on(ptn::all(ptn::tup(ptn::eq<true>, _),
                         ptn::tup(_, ptn::eq<true>))
                    >> 1,
                $(ptn::tup(ptn::eq<false>, _)) >> 2,
                ptn::tup(ptn::eq<true>, ptn::eq<false>) >> 3);
  }
  static_assert(whole(true, true) == 1 && whole(false, true) == 2
                && whole(true, false) == 3);

  int wait(Light l, std::optional<int> delay, int extra) {
    return ptn::match(l, delay, extra)
           | on(
               ptn::tup(ptn::eq<Light::Green>, _, _) >> 0,
               ptn::tup(_, ptn::none, _) >> -1,
               ptn::tup(ptn::any(ptn::eq<Light::Red>,
                                 ptn::eq<Light::Amber>),
                        ptn::some($),
                        $)
                   >> [](int d, int e) { return d + e; });
  }
} // namespace

TEST(MatchMultiple, CasesCoverEveryCombination) {
  EXPECT_EQ(wait(Light::Green, 5, 1), 0);
  EXPECT_EQ(wait(Light::Red, std::nullopt, 1), -1);
  EXPECT_EQ(wait(Light::Amber, 5, 1), 6);

  using Value = std::variant<int, std::string>;
  auto kind   = [](const Value &v, std::pair<bool, bool> flags) {
    return ptn::match(v, flags)
           | on(ptn::tup(ptn::is<int>, _) >> 1,
                ptn::tup(_, ptn::tup(ptn::eq<true>, _)) >> 2,
                ptn::tup(ptn::is<std::string>, ptn::tup(_, $)) >> 3);
  };
  EXPECT_EQ(kind(std::string("s"), {true, false}), 2);
  EXPECT_EQ(kind(std::string("s"), {false, true}), 3);

  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  constexpr Light not_a_light = static_cast<Light>(7);
  EXPECT_THROW(wait(not_a_light, 1, 1), ptn::bad_domain);

  // Any tuple-like subject, nested too. Elements in range are
  // skipped; the one at fault throws.
  auto last = [](std::pair<Value, std::pair<Light, Light>> p) {
    return ptn::match(p)
           | on(ptn::tup(_,
                         ptn::tup(_,
                                  ptn::any(ptn::eq<Light::Red>,
                                           ptn::eq<Light::Amber>,
                                           ptn::eq<Light::Green>)))
                >> 1);
  };
  EXPECT_EQ(last({1, {Light::Red, Light::Green}}), 1);
  EXPECT_THROW(last({1, {Light::Red, not_a_light}}),
               ptn::bad_domain);
}

namespace {
  // Each failing case runs the rest of the chain once: the code for
  // an owned subject used to double with every tup(...) case (#200).
  int row(int a, int b) {
    return ptn::match(a, b)
           | on(ptn::tup(0, _) >> 0,
                ptn::tup(1, _) >> 1,
                ptn::tup(2, _) >> 2,
                ptn::tup(3, _) >> 3,
                ptn::tup(4, _) >> 4,
                ptn::tup(5, _) >> 5,
                ptn::tup(6, _) >> 6,
                ptn::tup(7, _) >> 7,
                ptn::tup(8, _) >> 8,
                ptn::tup(9, _) >> 9,
                ptn::tup(10, _) >> 10,
                ptn::tup(11, _) >> 11,
                ptn::tup(12, _) >> 12,
                ptn::tup(13, _) >> 13,
                ptn::tup(14, _) >> 14,
                ptn::tup(15, _) >> 15,
                _ >> -1);
  }
} // namespace

TEST(MatchMultiple, ManyTupleCasesOnAnOwnedSubject) {
  EXPECT_EQ(row(0, 9), 0);
  EXPECT_EQ(row(15, 9), 15);
  EXPECT_EQ(row(16, 9), -1);
}

namespace {
  // Five alternatives or more: match(a, b) switches on a's (#210).
  using Five = std::variant<int, double, std::string, char, long>;

  int pair_rule(const Five &a, const Five &b) {
    return ptn::match(a, b)
           | on(
               ptn::tup(ptn::is<int>($[_ > 0]), ptn::is<int>($)) >>
                   [](int x, int y) { return x + y; },
               ptn::tup(ptn::is<int>, ptn::is<std::string>) >> 10,
               ptn::tup(ptn::is<std::string>($), _) >>
                   [](const std::string &s) {
                     return static_cast<int>(s.size());
                   },
               ptn::tup(ptn::alt<3>, ptn::is<char>) >> 30,
               ptn::tup(_, ptn::is<long>) >> 40,
               _ >> -1);
  }
} // namespace

TEST(MatchMultiple, SwitchOnAVariantSubject) {
  EXPECT_EQ(pair_rule(2, 3), 5);
  EXPECT_EQ(pair_rule(-2, 3), -1); // the guard fails, no later rule
  EXPECT_EQ(pair_rule(1, std::string("s")), 10);
  EXPECT_EQ(pair_rule(std::string("abc"), 1.5), 3);
  EXPECT_EQ(pair_rule('x', 'y'), 30);
  EXPECT_EQ(pair_rule('x', 1), -1);
  EXPECT_EQ(pair_rule(2.5, 7L), 40);
  EXPECT_EQ(pair_rule(2, 7L), 40);
  // Owned subjects move only into the selected handler.
  auto moved = ptn::match(Five(std::string("owned")), Five(1))
               | on(
                   ptn::tup(ptn::is<std::string>($), _) >>
                       [](std::string s) { return s; },
                   _ >> std::string());
  EXPECT_EQ(moved, "owned");
}

TEST(MatchMultiple, OneSubjectIsNotUnpacked) {
  // A single tuple subject stays one subject.
  auto r = ptn::match(std::pair<int, int>{1, 2})
           | on(ptn::tup($, $) >>
                [](int a, int b) { return a * 10 + b; });
  EXPECT_EQ(r, 12);
  auto whole = ptn::match(1, 2)
               | on(_ >> [](const std::tuple<int, int> &t) {
                   return std::get<1>(t);
                 });
  EXPECT_EQ(whole, 2);
}
