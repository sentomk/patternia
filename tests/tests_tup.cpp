#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

using namespace ptn;

namespace tup_tests {
  // Tuple-like through a member get<I>().
  struct Vec {
    double x;
    double y;
    template <std::size_t I>
    constexpr const double &get() const {
      if constexpr (I == 0)
        return x;
      else
        return y;
    }
  };

  // Tuple-like through get<I> found by argument-dependent lookup.
  struct Range {
    int lo;
    int hi;
  };
  template <std::size_t I>
  constexpr const int &get(const Range &r) {
    if constexpr (I == 0)
      return r.lo;
    else
      return r.hi;
  }
} // namespace tup_tests

template <>
struct std::tuple_size<tup_tests::Vec>
    : std::integral_constant<std::size_t, 2> {};
template <std::size_t I>
struct std::tuple_element<I, tup_tests::Vec> {
  using type = double;
};
template <>
struct std::tuple_size<tup_tests::Range>
    : std::integral_constant<std::size_t, 2> {};
template <std::size_t I>
struct std::tuple_element<I, tup_tests::Range> {
  using type = int;
};

namespace {
  struct Counts {
    int copies = 0;
    int moves  = 0;
  };

  struct Tracked {
    Counts *counts;
    int     value;
    Tracked(Counts &c, int v) : counts(&c), value(v) {
    }
    Tracked(const Tracked &other)
        : counts(other.counts), value(other.value) {
      ++counts->copies;
    }
    Tracked(Tracked &&other) noexcept
        : counts(other.counts), value(other.value) {
      ++counts->moves;
      other.value = -1;
    }
    Tracked &operator=(const Tracked &) = default;
    Tracked &operator=(Tracked &&)      = default;
    ~Tracked()                          = default;
  };

  const char *fizzbuzz(int i) {
    return match(std::pair<int, int>{i % 3, i % 5})
           | on(tup(0, 0) >> "fizzbuzz",
                tup(0, _) >> "fizz",
                tup(_, 0) >> "buzz",
                tup(_, _) >> "number");
  }

  constexpr int second_if_first_zero(std::pair<int, int> p) {
    return match(p)
           | on(tup(0, $) >> [](int y) { return y; }, _ >> -1);
  }
} // namespace

TEST(Tup, MatchesEachElementAgainstItsSubpattern) {
  EXPECT_STREQ(fizzbuzz(15), "fizzbuzz");
  EXPECT_STREQ(fizzbuzz(9), "fizz");
  EXPECT_STREQ(fizzbuzz(10), "buzz");
  EXPECT_STREQ(fizzbuzz(7), "number");
}

TEST(Tup, BindingsFollowTheWrittenOrderAndGuards) {
  auto kv = [](const std::pair<int, std::string> &p) {
    return match(p)
           | on(
               tup(0, _) >> -1,
               tup($[_ > 0], $) >>
                   [](int k, const std::string &v) {
                     return k * 100 + static_cast<int>(v.size());
                   },
               tup($, $)[([](int k, const std::string &v) {
                 return k < 0 && v.empty();
               })] >> -2,
               _ >> -3);
  };
  EXPECT_EQ(kv({0, "a"}), -1);
  EXPECT_EQ(kv({2, "abc"}), 203);
  EXPECT_EQ(kv({-1, ""}), -2);
  EXPECT_EQ(kv({-1, "x"}), -3);
}

TEST(Tup, BindingsReferToTheSubjectElements) {
  std::tuple<int, std::string> t{1, "a"};
  auto                         same = match(t)
              | on(tup($, $) >>
                   [&](const int &i, const std::string &s) {
                     return &i == &std::get<0>(t)
                            && &s == &std::get<1>(t);
                   });
  EXPECT_TRUE(same);
}

TEST(Tup, StdArrayAndTuple) {
  auto middle = [](const std::array<int, 3> &a) {
    return match(a)
           | on(tup(1, $, 3) >> [](int m) { return m; }, _ >> -1);
  };
  EXPECT_EQ(middle({1, 7, 3}), 7);
  EXPECT_EQ(middle({1, 7, 4}), -1);

  auto r = match(std::tuple<int, char, bool>{1, 'x', true})
           | on(tup(1, any('x', 'y'), true) >> 1, _ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(Tup, UserTupleLikeTypes) {
  auto area = match(tup_tests::Vec{3, 4})
              | on(tup($, $) >>
                   [](double x, double y) { return x * y; });
  auto lo = match(tup_tests::Range{2, 9})
            | on(tup($, 9) >> [](int l) { return l; }, _ >> -1);
  EXPECT_DOUBLE_EQ(area, 12);
  EXPECT_EQ(lo, 2);
}

TEST(Tup, NestedPatterns) {
  using Element = std::tuple<std::variant<int, std::string>,
                             std::optional<int>>;
  auto sum      = [](const Element &e) {
    return match(e)
           | on(
               tup(is<int>($), some($)) >>
                   [](int a, int b) { return a + b; },
               tup(is<std::string>, none) >> 0,
               _ >> -1);
  };
  EXPECT_EQ(sum({1, 2}), 3);
  EXPECT_EQ(sum({std::string("s"), std::nullopt}), 0);
  EXPECT_EQ(sum({1, std::nullopt}), -1);
}

TEST(Tup, WholeValueAndElementsTogether) {
  auto r = match(std::pair<int, int>{4, 5})
           | on(
               $(tup($, 5)) >>
                   [](const std::pair<int, int> &p, int first) {
                     return p.second * 10 + first;
                   },
               _ >> -1);
  EXPECT_EQ(r, 54);
}

TEST(Tup, BindingPatternTypes) {
  using pair_t = std::pair<int, int>;
  static_assert(!ptn::detail::pat::traits::is_binding_pattern_v<
                decltype(tup(0, _))>);
  static_assert(ptn::detail::pat::traits::is_binding_pattern_v<
                decltype(tup($, 0))>);
  static_assert(
      std::is_same_v<ptn::detail::pat::base::
                         binding_args_t<decltype(tup($, $)), pair_t>,
                     std::tuple<const int &, const int &>>);
}

TEST(Tup, TotalLastCaseCompletesTheMatch) {
  // fizzbuzz above has no `_`; a variant alternative counts too.
  using Value = std::variant<int, std::pair<int, int>>;
  auto kind   = [](const Value &v) {
    return match(v)
           | on(
               is<int> >> 0,
               is<std::pair<int, int>>(tup(_, $)) >>
                   [](int second) { return second; });
  };
  EXPECT_EQ(kind(1), 0);
  EXPECT_EQ(kind(std::pair<int, int>{1, 2}), 2);
}

TEST(Tup, ConstantEvaluationAndCachedPacks) {
  static_assert(second_if_first_zero({0, 9}) == 9);
  static_assert(second_if_first_zero({1, 9}) == -1);
  auto cached = [](const std::pair<int, int> &p) {
    return match(p)
           | PTN_ON(
               tup(0, 0) >> 0,
               tup($, $) >> [](int a, int b) { return a * b; });
  };
  EXPECT_EQ(cached({0, 0}), 0);
  EXPECT_EQ(cached({3, 4}), 12);
}

TEST(Tup, OwnedElementMovesOnlyAfterTheCaseIsSelected) {
  Counts                   counts;
  std::tuple<Tracked, int> t{Tracked(counts, 7), 1};
  counts = {};

  auto r = match(std::move(t))
           | on(
               tup($, $[_ > 5]) >>
                   [](Tracked &&x, int) {
                     Tracked owned = std::move(x);
                     return owned.value + 100;
                   },
               tup($, _) >>
                   [](Tracked &&x) {
                     Tracked owned = std::move(x);
                     return owned.value;
                   });

  EXPECT_EQ(r, 7);
  EXPECT_EQ(counts.copies, 0);
  // One move into the match context, one into the handler. A guard
  // that consumed the element would have left the handler -1.
  EXPECT_EQ(counts.moves, 2);
}

TEST(Tup, OwnedMoveOnlyElement) {
  std::pair<std::unique_ptr<int>, int> p{std::make_unique<int>(3),
                                         1};
  auto                                 r = match(std::move(p))
           | on(
               tup($, 2) >>
                   [](std::unique_ptr<int> ptr) {
                     return *ptr + 10;
                   },
               tup($, 1) >>
                   [](std::unique_ptr<int> ptr) { return *ptr; },
               _ >> -1);
  EXPECT_EQ(r, 3);
  // The selected case moved the element out; the source is checked
  // on purpose.
  // NOLINTNEXTLINE(bugprone-use-after-move)
  EXPECT_EQ(p.first, nullptr);
}

TEST(Tup, OwnedConstElementStaysConst) {
  auto r = match(std::tuple<int, const int>{4, 1})
           | on(tup($, $) >> [](auto &&value, auto &&tag) {
               static_assert(
                   std::is_same_v<decltype(value), int &&>);
               static_assert(
                   std::is_same_v<decltype(tag), const int &&>);
               return value * 10 + tag;
             });
  EXPECT_EQ(r, 41);
}

TEST(Tup, OwnedTupleBorrowsReferenceElements) {
  // The match owns the tuple, not the string its first element
  // refers to: that element is borrowed, as in a match on an lvalue,
  // while the element held by value still moves into the handler.
  std::string                                     kept = "kept";
  std::tuple<std::string &, std::unique_ptr<int>> t(
      kept, std::make_unique<int>(5));
  auto r = match(std::move(t))
           | on(tup($, $) >>
                [](auto &&name, std::unique_ptr<int> p) {
                  static_assert(std::is_same_v<decltype(name),
                                               const std::string &>);
                  return static_cast<int>(name.size()) * 10 + *p;
                });
  EXPECT_EQ(r, 45);
  EXPECT_EQ(kept, "kept");
}
