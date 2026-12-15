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
               _ >> -3); // coverage across positions: not analysed
                         // yet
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
