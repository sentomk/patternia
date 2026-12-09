// Feasibility probe for #153 (PTN_LAMBDA), not a library feature.
//
// Checks that the two-call form PTN_LAMBDA(names...)(expression)
// works on every compiler and preprocessor in CI, in particular
// MSVC's traditional preprocessor, and keeps the single-call
// alternative PTN_LAMBDA_ALT((names...), expression) as a fallback.
// The macros are defined here so nothing reaches the public headers.

#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <memory>
#include <string>
#include <utility>
#include <variant>

// Macro parameters here are parameter names, which take no
// parentheses.
// NOLINTBEGIN(bugprone-macro-parentheses)
#define PROBE_P1(a)                auto &&a
#define PROBE_P2(a, b)             auto &&a, auto &&b
#define PROBE_P3(a, b, c)          PROBE_P2(a, b), auto &&c
#define PROBE_P4(a, b, c, d)       PROBE_P3(a, b, c), auto &&d
#define PROBE_P5(a, b, c, d, e)    PROBE_P4(a, b, c, d), auto &&e
#define PROBE_P6(a, b, c, d, e, f) PROBE_P5(a, b, c, d, e), auto &&f
#define PROBE_P7(a, b, c, d, e, f, g)                               \
  PROBE_P6(a, b, c, d, e, f), auto &&g
#define PROBE_P8(a, b, c, d, e, f, g, h)                            \
  PROBE_P7(a, b, c, d, e, f, g), auto &&h
#define PROBE_PICK(_1, _2, _3, _4, _5, _6, _7, _8, NAME, ...) NAME
#define PROBE_EXPAND(x)                                       x
#define PROBE_PARAMS(...)                                           \
  PROBE_EXPAND(PROBE_PICK(__VA_ARGS__,                              \
                          PROBE_P8,                                 \
                          PROBE_P7,                                 \
                          PROBE_P6,                                 \
                          PROBE_P5,                                 \
                          PROBE_P4,                                 \
                          PROBE_P3,                                 \
                          PROBE_P2,                                 \
                          PROBE_P1, )(__VA_ARGS__))

// Two-call form: the expansion ends with a function-like macro name
// that takes the parenthesized expression following in the source.
#define PROBE_BODY(...)                                             \
  { return __VA_ARGS__; })
#define PTN_LAMBDA(...) ([](PROBE_PARAMS(__VA_ARGS__)) PROBE_BODY

// Single-call fallback.
#define PROBE_UNPAREN(...) __VA_ARGS__
#define PTN_LAMBDA_ALT(names, ...)                                  \
  ([](PROBE_EXPAND(PROBE_PARAMS(PROBE_UNPAREN names))) {            \
    return __VA_ARGS__;                                             \
  })

// NOLINTEND(bugprone-macro-parentheses)

using namespace ptn;

namespace {
  struct Point {
    int x;
    int y;
  };
  struct Order {
    std::string sku;
    int         qty;
    int         unit;
  };
  struct Job {
    std::unique_ptr<int> task;
    int                  prio;
  };
  struct Eight {
    int a, b, c, d, e, f, g, h;
  };

  constexpr auto pt    = has<&Point::x, &Point::y>;
  constexpr auto order = has<&Order::sku, &Order::qty, &Order::unit>;

  int add(int a, int b) {
    return a + b;
  }
} // namespace

TEST(LambdaMacroProbe, TwoCallHandlerAndGuard) {
  auto where = [](const Point &p) {
    return match(p)
           | on(pt(0, 0) >> 0,
                pt($, $)[PTN_LAMBDA(x, y)(x == y)] >> 1,
                pt($, $) >> PTN_LAMBDA(x, y)(x * 10 + y));
  };
  EXPECT_EQ(where({0, 0}), 0);
  EXPECT_EQ(where({2, 2}), 1);
  EXPECT_EQ(where({1, 2}), 12);
}

TEST(LambdaMacroProbe, TwoCallCommaInExpressionAndThreeNames) {
  auto price = [](const Order &o) {
    return match(o)
           | on(order($, $, $) >> PTN_LAMBDA(s, q, u)(
                    static_cast<int>(s.size()) + add(q, u)));
  };
  EXPECT_EQ(price(Order{"ab", 3, 4}), 9);
}

TEST(LambdaMacroProbe, TwoCallEightNames) {
  constexpr auto all = has<&Eight::a,
                           &Eight::b,
                           &Eight::c,
                           &Eight::d,
                           &Eight::e,
                           &Eight::f,
                           &Eight::g,
                           &Eight::h>;
  auto           sum = match(Eight{1, 2, 3, 4, 5, 6, 7, 8})
             | on(all($, $, $, $, $, $, $, $)
                  >> PTN_LAMBDA(a, b, c, d, e, f, g, h)(
                      a + b + c + d + e + f + g + h));
  EXPECT_EQ(sum, 36);
}

TEST(LambdaMacroProbe, TwoCallNarrowedAlternativeAndCachedPack) {
  using Value = std::variant<int, Point>;
  auto kind   = [](const Value &v) {
    return match(v)
           | PTN_ON(is<int> >> PTN_LAMBDA(i)(i * 2),
                    is<Point> >> PTN_LAMBDA(p)(p.x + p.y));
  };
  EXPECT_EQ(kind(4), 8);
  EXPECT_EQ(kind(Point{1, 2}), 3);
}

TEST(LambdaMacroProbe, TwoCallOwnedMoveAndPipe) {
  auto take = [](Job job) {
    return match(std::move(job))
           | on(has<&Job::task, &Job::prio>($, _)
                >> PTN_LAMBDA(t)(*std::unique_ptr<int>(
                    std::forward<decltype(t)>(t))));
  };
  EXPECT_EQ(take(Job{std::make_unique<int>(7), 1}), 7);

  auto text = match(Point{1, 2})
              | on(pt($, $) >> PTN_LAMBDA(x, y)(x + y) |
                   [](int v) { return std::to_string(v); });
  EXPECT_EQ(text, "3");
}

TEST(LambdaMacroProbe, SingleCallFallback) {
  auto where = [](const Point &p) {
    return match(p)
           | on(pt($, $)[PTN_LAMBDA_ALT((x, y), x == y)] >> 1,
                pt($, $) >> PTN_LAMBDA_ALT((x, y), add(x, y)));
  };
  EXPECT_EQ(where({2, 2}), 1);
  EXPECT_EQ(where({1, 2}), 3);
}
