#include <ptn/patternia.hpp>
#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <type_traits>
#include <variant>

namespace {
  using namespace ptn;

  TEST(SomeNone, OptionalStatesAndOrderedSubpatterns) {
    auto classify = [](const std::optional<int> &value) {
      return match(value)
             | PTN_ON(
                 some(0) >> 10,
                 some($[_ < 0]) >> -_,
                 some >> [](int n) { return n; },
                 none >> -1);
    };
    EXPECT_EQ(classify(std::nullopt), -1);
    EXPECT_EQ(classify(0), 10);
    EXPECT_EQ(classify(-5), 5);
    EXPECT_EQ(classify(7), 7);

    std::optional<int *> present_null{nullptr};
    EXPECT_EQ(match(present_null)
                  | on(some(none) >> 2, some >> 1, none >> 0),
              2);
  }

  TEST(SomeNone, NarrowsOnlyWhenTheHandlerTakesAnArgument) {
    std::optional<int> value{0};
    EXPECT_EQ(
        match(value)
            | on(
                some >>
                    [](auto &&...args) { return sizeof...(args); },
                none >> 1u),
        0u);
    EXPECT_EQ(
        match(value)
            | on(
                some >> [&](const int &n) { return &n == &*value; },
                none >> false),
        true);
    EXPECT_EQ(match(value) | on(some >> (_ + 3), none >> -1), 3);
    EXPECT_EQ(
        match(std::optional<std::variant<int, double>>{4})
            | on(
                some(is<int>) >> [](int n) { return n; }, _ >> -1),
        4);
  }

  TEST(SomeNone, BindsMembersThroughNestedPatterns) {
    struct Point {
      int x;
      int y;
    };
    using Shape      = std::variant<Point, int>;
    const auto cases = on<int>(
        some(is<Point>(has<&Point::x, &Point::y>(
            $, $)))[([](int x, int y) { return x < y; })]
            >> [](int x, int y) { return x + y; },
        _ >> -1);
    std::optional<Shape> p{Point{2, 5}};
    EXPECT_EQ(match(p) | cases, 7);
    EXPECT_EQ(match(std::optional<Shape>{Point{3, 1}}) | cases, -1);
    EXPECT_EQ(match(std::optional<Shape>{4}) | cases, -1);
  }

  TEST(SomeNone,
       EmptySkipsNestedPredicateAndCombinatorsCoverBothStates) {
    int  calls   = 0;
    auto counted = pred([&](int) {
      ++calls;
      return true;
    });
    auto cases   = on(some(counted) >> 1, any(none, some(_)) >> 2);
    EXPECT_EQ(match(std::optional<int>{}) | cases, 2);
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(match(std::optional<int>{0}) | cases, 1);
    EXPECT_EQ(calls, 1);
  }

  TEST(SomeNone, OwnedOptionalMovesOnlyAfterTheGuardAccepts) {
    using Ptr   = std::unique_ptr<int>;
    auto reject = [](const Ptr &p) { return *p == 0; };
    auto cases  = on(
        some($)[reject] >> [](Ptr) { return -2; },
        some($) >> [](Ptr p) { return *p; },
        none >> -1);
    EXPECT_EQ(
        match(std::optional<Ptr>{std::make_unique<int>(8)}) | cases,
        8);
    EXPECT_EQ(match(std::optional<Ptr>{std::make_unique<int>(8)})
                  | on(
                      some >> [](Ptr p) { return *p; }, none >> -1),
              8);
  }

  TEST(SomeNone, PointerSubjectsBorrowTheirPointees) {
    auto cases = on(
        some($) >>
            [](auto &&value) {
              static_assert(
                  std::is_same_v<decltype(value), const int &>);
              return value;
            },
        none >> -1);
    int  n = 6;
    int *p = &n;
    EXPECT_EQ(match(p) | cases, 6);
    EXPECT_EQ(match(static_cast<int *>(nullptr)) | cases, -1);
    EXPECT_EQ(match(std::make_unique<int>(7)) | cases, 7);
    EXPECT_EQ(match(std::shared_ptr<int>{}) | cases, -1);
    auto shared = std::make_shared<std::unique_ptr<int>>(
        std::make_unique<int>(9));
    EXPECT_EQ(
        match(std::shared_ptr<std::unique_ptr<int>>{shared})
            | on(
                some >>
                    [](auto &&v) {
                      static_assert(std::is_same_v<
                                    decltype(v),
                                    const std::unique_ptr<int> &>);
                      return *v;
                    },
                none >> -1),
        9);
    EXPECT_EQ(**shared, 9);
  }
} // namespace
