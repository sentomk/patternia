#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <memory>
#include <string>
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

  struct Line {
    Point a;
    Point b;
  };

  struct Order {
    std::string sku;
    int         qty;
    int         unit;
  };

  struct Refund {
    int amount;
  };

  struct Slot {
    std::variant<int, std::string> value;
  };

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

  struct Job {
    Tracked task;
    int     prio;
  };

  struct Owner {
    std::unique_ptr<int> ptr;
    int                  tag;
  };

  constexpr auto pt    = has<&Point::x, &Point::y>;
  constexpr auto order = has<&Order::sku, &Order::qty, &Order::unit>;

  const char *where(const Point &p) {
    return match(p)
           | on(pt(0, 0) >> "origin",
                pt($[_ > 0], 0) >> "positive x axis",
                pt(_, 0) >> "x axis",
                pt($, $)[([](int x, int y) { return x == y; })]
                    >> "diagonal",
                _ >> "elsewhere");
  }

  constexpr int y_on_axis(Point p) {
    return match(p)
           | on(pt(0, $) >> [](int y) { return y; }, _ >> -1);
  }
} // namespace

TEST(HasSubpatterns, MatchesEachMemberAgainstItsSubpattern) {
  EXPECT_STREQ(where({0, 0}), "origin");
  EXPECT_STREQ(where({3, 0}), "positive x axis");
  EXPECT_STREQ(where({-3, 0}), "x axis");
  EXPECT_STREQ(where({2, 2}), "diagonal");
  EXPECT_STREQ(where({1, 5}), "elsewhere");
}

TEST(HasSubpatterns, SingleMember) {
  auto on_x_axis = [](const Point &p) {
    return match(p) | on(has<&Point::y>(0) >> true, _ >> false);
  };
  EXPECT_TRUE(on_x_axis({7, 0}));
  EXPECT_FALSE(on_x_axis({7, 1}));
}

TEST(HasSubpatterns, BindingsFollowTheWrittenOrder) {
  auto r = match(Point{1, 2})
           | on(
               has<&Point::y, &Point::x>($, $) >>
                   [](int y, int x) { return y * 10 + x; },
               _ >> -1);
  EXPECT_EQ(r, 21);
}

TEST(HasSubpatterns, BindingsReferToTheSubjectMembers) {
  Point p{1, 2};
  auto  same = match(p)
              | on(
                  pt($, $) >>
                      [&](const int &x, const int &y) {
                        return &x == &p.x && &y == &p.y;
                      },
                  _ >> false);
  EXPECT_TRUE(same);
}

TEST(HasSubpatterns, SubpatternsAcceptCombinatorsAndPredicates) {
  auto classify = [](const Point &p) {
    return match(p)
           | on(pt(any(1, 2), !lit(0)) >> 1,
                pt(pred([](int v) { return v < 0; }), _) >> 2,
                _ >> 0);
  };
  EXPECT_EQ(classify({1, 5}), 1);
  EXPECT_EQ(classify({2, 0}), 0);
  EXPECT_EQ(classify({-4, 0}), 2);
  EXPECT_EQ(classify({3, 3}), 0);
}

TEST(HasSubpatterns, NestedMemberSubpatterns) {
  Line l{{1, 2}, {3, 4}};
  auto y = match(l)
           | on(
               has<&Line::a>(pt(1, $)) >> [](int v) { return v; },
               _ >> -1);
  auto ends = match(l)
              | on(
                  has<&Line::a, &Line::b>(pt($, _), pt(_, $)) >>
                      [](int ax, int by) { return ax * 10 + by; },
                  _ >> -1);
  auto miss = match(l)
              | on(
                  has<&Line::a>(pt(9, $)) >> [](int v) { return v; },
                  _ >> -1);
  EXPECT_EQ(y, 2);
  EXPECT_EQ(ends, 14);
  EXPECT_EQ(miss, -1);
}

TEST(HasSubpatterns, InsideAVariantAlternative) {
  auto price = [](const std::variant<Order, Refund> &e) {
    return match(e)
           | on(
               is<Order>(order(_, 0, _)) >> 0,
               is<Order>(order($, $[_ > 100], $)) >>
                   [](const std::string &sku, int q, int u) {
                     return static_cast<int>(sku.size())
                            + q * u * 9 / 10;
                   },
               is<Order>(order(_, $, $)) >>
                   [](int q, int u) { return q * u; },
               is<Refund> >> -1,
               _ >> -2);
  };
  EXPECT_EQ(price(Order{"a", 0, 5}), 0);
  EXPECT_EQ(price(Order{"ab", 200, 10}), 1802);
  EXPECT_EQ(price(Order{"a", 3, 10}), 30);
  EXPECT_EQ(price(Refund{4}), -1);
}

TEST(HasSubpatterns, VariantMemberSubpattern) {
  auto read = [](const Slot &s) {
    return match(s)
           | on(
               has<&Slot::value>(is<int>($)) >>
                   [](int v) { return v; },
               has<&Slot::value>(is<std::string>) >> -1,
               _ >> -2);
  };
  EXPECT_EQ(read(Slot{5}), 5);
  EXPECT_EQ(read(Slot{std::string("x")}), -1);
}

TEST(HasSubpatterns, WholeValueAndMembersTogether) {
  auto r = match(Point{4, 5})
           | on(
               $(pt($, 5)) >> [](const Point &p,
                                 int x) { return p.y * 10 + x; },
               _ >> -1);
  EXPECT_EQ(r, 54);
}

TEST(HasSubpatterns, NonBindingCaseHandlerReceivesTheSubject) {
  auto r = match(Point{4, 0})
           | on(
               pt(_, 0) >> [](const Point &p) { return p.x; },
               _ >> -1);
  EXPECT_EQ(r, 4);
}

TEST(HasSubpatterns, ExpressionHandlerOverOneBinding) {
  auto r = match(Point{4, 0}) | on(pt($, 0) >> _ * 3, _ >> -1);
  EXPECT_EQ(r, 12);
}

TEST(HasSubpatterns, BindingPatternTypes) {
  using non_binding_t = decltype(pt(0, _));
  using binding_t     = decltype(pt($, 0));
  static_assert(!ptn::detail::pat::traits::is_binding_pattern_v<
                non_binding_t>);
  static_assert(
      ptn::detail::pat::traits::is_binding_pattern_v<binding_t>);
  static_assert(
      std::is_same_v<ptn::detail::pat::base::
                         binding_args_t<decltype(pt($, $)), Point>,
                     std::tuple<const int &, const int &>>);
}

TEST(HasSubpatterns, ConstantEvaluation) {
  static_assert(y_on_axis(Point{0, 9}) == 9);
  static_assert(y_on_axis(Point{1, 9}) == -1);
  EXPECT_EQ(y_on_axis(Point{0, 3}), 3);
}

TEST(HasSubpatterns, CachedCasePacks) {
  auto cached = [](const Point &p) {
    return match(p)
           | PTN_ON(
               pt(0, 0) >> 1,
               pt($, _) >> [](int x) { return x; },
               _ >> -1);
  };
  EXPECT_EQ(cached({0, 0}), 1);
  EXPECT_EQ(cached({5, 1}), 5);
}

TEST(HasSubpatterns, OwnedMemberMovesOnlyAfterTheCaseIsSelected) {
  Counts counts;
  Job    job{Tracked(counts, 7), 9};
  counts = {};

  auto r = match(std::move(job))
           | on(
               has<&Job::task, &Job::prio>($, $[_ > 10]) >>
                   [](Tracked &&t, int) {
                     Tracked owned = std::move(t);
                     return owned.value + 100;
                   },
               has<&Job::task, &Job::prio>($, _) >>
                   [](Tracked &&t) {
                     Tracked owned = std::move(t);
                     return owned.value;
                   },
               _ >> -1);

  EXPECT_EQ(r, 7);
  EXPECT_EQ(counts.copies, 0);
  // One move into the match context, one into the handler. A guard
  // that consumed the member would have left the handler -1.
  EXPECT_EQ(counts.moves, 2);
  // The selected case moved the member out; the source is checked
  // on purpose.
  // NOLINTNEXTLINE(bugprone-use-after-move)
  EXPECT_EQ(job.task.value, -1);
}

TEST(HasSubpatterns, OwnedMoveOnlyMemberAndRejectedSubpattern) {
  Owner owner{std::make_unique<int>(3), 1};
  auto  r = match(std::move(owner))
           | on(
               has<&Owner::ptr, &Owner::tag>($, 2) >>
                   [](std::unique_ptr<int> p) { return *p + 10; },
               has<&Owner::ptr, &Owner::tag>($, 1) >>
                   [](std::unique_ptr<int> p) { return *p; },
               _ >> -1);
  EXPECT_EQ(r, 3);
  // The selected case moved the member out; the source is checked
  // on purpose.
  // NOLINTNEXTLINE(bugprone-use-after-move)
  EXPECT_EQ(owner.ptr, nullptr);
}

TEST(HasSubpatterns, OwnedNestedMembers) {
  Counts counts;
  struct Wrapper {
    Job inner;
  };
  Wrapper w{Job{Tracked(counts, 4), 1}};
  counts = {};
  auto r = match(std::move(w))
           | on(
               has<&Wrapper::inner>(
                   has<&Job::task, &Job::prio>($, 1))
                   >>
                   [](Tracked &&t) {
                     Tracked owned = std::move(t);
                     return owned.value;
                   },
               _ >> -1);
  EXPECT_EQ(r, 4);
  EXPECT_EQ(counts.copies, 0);
  // One move into the match context, one into the handler. A guard
  // that consumed the member would have left the handler -1.
  EXPECT_EQ(counts.moves, 2);
}

TEST(HasSubpatterns, OwnedConstMemberStaysConst) {
  struct Tagged {
    int       value;
    const int tag;
  };
  auto r = match(Tagged{4, 1})
           | on(
               has<&Tagged::value, &Tagged::tag>($, $) >>
                   [](auto &&value, auto &&tag) {
                     static_assert(
                         std::is_same_v<decltype(value), int &&>);
                     static_assert(std::is_same_v<decltype(tag),
                                                  const int &&>);
                     return value * 10 + tag;
                   },
               _ >> -1);
  EXPECT_EQ(r, 41);
}
