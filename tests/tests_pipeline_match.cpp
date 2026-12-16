#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <memory>
#include <array>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

using namespace ptn;

TEST(PipelineMatch, LitMatchesFirstCase) {
  int x      = 1;
  int result = match(x) | on(eq<>(1) >> 42, _ >> 0);

  EXPECT_EQ(result, 42);
}

TEST(PipelineMatch, LitFallsToWildcard) {
  int x      = 99;
  int result = match(x) | on(eq<>(1) >> 42, eq<>(2) >> 84, _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(PipelineMatch, LitMultipleCasesSelectsCorrect) {
  int x      = 3;
  int result = match(x)
               | on(eq<>(1) >> 10,
                    eq<>(2) >> 20,
                    eq<>(3) >> 30,
                    _ >> 0);

  EXPECT_EQ(result, 30);
}

TEST(PipelineMatch, CompileTimeLitMatchesValue) {
  int x      = 2;
  int result = match(x) | on(eq<1> >> 10, eq<2> >> 20, _ >> 0);

  EXPECT_EQ(result, 20);
}

TEST(PipelineMatch, VoidHandlerSideEffect) {
  int x   = 1;
  int hit = 0;

  match(x) | on(eq<>(1) >> [&] { hit = 1; }, _ >> [&] { hit = -1; });

  EXPECT_EQ(hit, 1);
}

TEST(PipelineMatch, LambdaHandlerReturnsValue) {
  int x      = 5;
  int result = match(x) | on(eq<>(5) >> [] { return 500; }, _ >> 0);

  EXPECT_EQ(result, 500);
}

TEST(PipelineMatch, VariantTypeIsDispatch) {
  using V = std::variant<int, std::string>;
  V v     = std::string("hello");

  int result = match(v)
               | on(is<int>() >> 1, is<std::string>() >> 2, _ >> 0);

  EXPECT_EQ(result, 2);
}

TEST(PipelineMatch, VariantTypeAsBindsValue) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(
                   $(is<int>()) >> [](int i) { return i * 2; },
                   _ >> 0);

  EXPECT_EQ(result, 84);
}

TEST(PipelineMatch, GuardedBindMatchesWhenTrue) {
  int x      = 10;
  int result = match(x)
               | on($[_ > 5] >> [](int v) { return v; }, _ >> 0);

  EXPECT_EQ(result, 10);
}

TEST(PipelineMatch, GuardedBindFallsWhenFalse) {
  int x      = 3;
  int result = match(x)
               | on($[_ > 5] >> [](int v) { return v; }, _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(PipelineMatch, FirstMatchWins) {
  int x      = 1;
  int result = match(x) | on(eq<>(1) >> 100, eq<>(1) >> 200, _ >> 0);

  EXPECT_EQ(result, 100);
}

TEST(PipelineMatch, FullyQualifiedWorks) {
  int x      = 1;
  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(1) >> 42, ptn::_ >> 0);

  EXPECT_EQ(result, 42);
}

TEST(PipelineMatch, UnderscoreWildcardMatchesAnything) {
  int x      = 999;
  int result = match(x) | on(eq<>(1) >> 10, _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(PipelineMatch, UnderscoreWildcardAsOnlyCase) {
  int x      = 42;
  int result = match(x) | on(_ >> 0);

  EXPECT_EQ(result, 0);
}

TEST(PipelineMatch, UnderscoreWildcardWithVoidHandler) {
  int x   = 1;
  int hit = 0;

  match(x) | on(_ >> [&] { hit = 1; });

  EXPECT_EQ(hit, 1);
}

TEST(PipelineMatch, DollarBindCapturesSubject) {
  int x      = 42;
  int result = match(x)
               | on($ >> [](int v) { return v * 2; }, _ >> 0);

  EXPECT_EQ(result, 84);
}

TEST(PipelineMatch, DollarFallbackPreservesFirstMatch) {
  int  calls = 0;
  auto run   = [&calls](int x) {
    return match(x)
           | on(
               eq<>(1) >> 10, $ >> [&calls](int v) {
                 ++calls;
                 return v * 2;
               });
  };

  EXPECT_EQ(run(1), 10);
  EXPECT_EQ(calls, 0);
  EXPECT_EQ(run(3), 6);
  EXPECT_EQ(calls, 1);
}

TEST(PipelineMatch, DollarFallbackBindsSubjectByConstReference) {
  const std::string  value = "subject";
  const std::string *bound = nullptr;
  ptn::match(value)
      | ptn::on(ptn::$ >> [&](const std::string &v) { bound = &v; });
  EXPECT_EQ(bound, &value);
}

TEST(PipelineMatch, DollarFallbackSupportsValueHandlers) {
  int x = 3;
  EXPECT_EQ(match(x) | on($ >> 7), 7);
  EXPECT_EQ(match(x) | on($() >> 8), 8);
  EXPECT_EQ(
      match(x)
          | on(
              eq<>(1) >> 0, $() >> [](int v) { return v * 2; }),
      6);
}

TEST(PipelineMatch,
     DollarFallbackSupportsStoredCasesAndMoveOnlyHandler) {
  int  x     = 3;
  auto cases = on(eq<>(1) >> 0, $ >> [](int v) { return v; });
  EXPECT_EQ(match(x) | cases, 3);
  x = 1;
  EXPECT_EQ(match(x) | cases, 0);
  EXPECT_EQ(match(x)
                | on($ >> [p = std::make_unique<int>(4)](
                              int v) { return *p + v; }),
            5);
}

TEST(PipelineMatch, DollarFallbackAfterRejectedGuard) {
  auto run = [](int x) {
    return match(x)
           | on($[_ > 0] >> 1, $ >> [](int v) { return v - 1; });
  };
  EXPECT_EQ(run(2), 1);
  EXPECT_EQ(run(-2), -3);
}

TEST(PipelineMatch, DollarFallbackBindsWholeVariant) {
  using V    = std::variant<int, std::string>;
  V    value = std::string("hello");
  auto cases = on(
      is<int> >> 1, $ >> [&value](const V &v) {
        EXPECT_EQ(&v, &value);
        return static_cast<int>(std::get<std::string>(v).size());
      });
  EXPECT_EQ(match(value) | cases, 5);
  value = 42;
  EXPECT_EQ(match(value) | cases, 1);
}

TEST(PipelineMatch, DollarFallbackPreservesTrailingWildcard) {
  int x              = 3;
  int wildcard_calls = 0;
  EXPECT_EQ(match(x)
                | on(
                    $ >> [](int v) { return v; },
                    _ >>
                        [&] {
                          ++wildcard_calls;
                          return -1;
                        }),
            3);
  EXPECT_EQ(wildcard_calls, 0);
}

TEST(PipelineMatch, DollarBindWithGuard) {
  int x      = 10;
  int result = match(x)
               | on($[_ > 5] >> [](int v) { return v; }, _ >> -1);

  EXPECT_EQ(result, 10);
}

TEST(PipelineMatch, DollarBindGuardRejects) {
  int x      = 3;
  int result = match(x)
               | on($[_ > 5] >> [](int v) { return v; }, _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(PipelineMatch, DollarWithValuePatternBindsSubject) {
  int  x     = 3;
  auto bound = [](int v) { return v * 10; };

  EXPECT_EQ(match(x) | on($(eq<>(3)) >> bound, _ >> 0), 30);
  EXPECT_EQ(match(x) | on($(eq<3>) >> bound, _ >> 0), 30);
  EXPECT_EQ(match(x) | on($(_) >> bound, _ >> 0), 30);
  EXPECT_EQ(match(x) | on($(any(eq<>(1), eq<>(3))) >> bound, _ >> 0),
            30);
  EXPECT_EQ(match(x) | on($(neg(eq<>(0))) >> bound, _ >> 0), 30);
}

TEST(PipelineMatch, DollarWithValuePatternFallsThroughOnMismatch) {
  int x = 4;

  EXPECT_EQ(match(x)
                | on(
                    $(eq<>(3)) >> [](int v) { return v; }, _ >> -1),
            -1);
}

TEST(PipelineMatch, DollarWithValuePatternAndGuard) {
  int  x   = 3;
  auto run = [](int v) {
    return match(v)
           | on(
               $(any(eq<>(1), eq<>(3)))[_ > 2] >>
                   [](int b) { return b; },
               _ >> -1);
  };

  EXPECT_EQ(run(x), 3);
  EXPECT_EQ(run(1), -1);
}

TEST(PipelineMatch, IsVariableTemplateMatchesType) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(is<int> >> 1, is<std::string> >> 2, _ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(PipelineMatch, AsVariableTemplateBindsValue) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(
                   $(is<int>) >> [](int i) { return i * 2; },
                   _ >> 0);

  EXPECT_EQ(result, 84);
}

TEST(PipelineMatch, IsWithSubPattern) {
  using V = std::variant<int, std::string>;
  V v     = std::string("hello");

  auto result = match(v)
                | on(
                    $(is<std::string>()) >>
                        [](const std::string &s) { return s; },
                    _ >> std::string("other"));

  EXPECT_EQ(result, "hello");
}

TEST(PipelineMatch, AsWithGuard) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(
                   $(is<int>())[_ > 100] >> [](int i) { return i; },
                   $(is<int>()) >> [](int i) { return -i; },
                   _ >> 0);

  EXPECT_EQ(result, -42);
}

TEST(PipelineMatch, AltVariableTemplateMatchesByIndex) {
  using V = std::variant<int, std::string, double>;
  V v     = 3.14;

  int result = match(v)
               | on(alt<0> >> 1, alt<1> >> 2, alt<2> >> 3, _ >> 0);

  EXPECT_EQ(result, 3);
}

TEST(PipelineMatch, ImplicitLitIntWithLambdaHandler) {
  int x      = 2;
  int result = match(x)
               | on(
                   1 >> [] { return 10; },
                   2 >> [] { return 20; },
                   _ >> 0);

  EXPECT_EQ(result, 20);
}

TEST(PipelineMatch, ImplicitLitFallsToWildcard) {
  int x      = 99;
  int result = match(x)
               | on(
                   1 >> [] { return 10; },
                   2 >> [] { return 20; },
                   _ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(PipelineMatch, ImplicitLitEquivalentToExplicit) {
  int x  = 3;
  int r1 = match(x) | on(3 >> [] { return 30; }, _ >> 0);
  int r2 = match(x) | on(eq<>(3) >> [] { return 30; }, _ >> 0);

  EXPECT_EQ(r1, r2);
}

TEST(PipelineMatch, DollarHasBindsStructuralMembers) {
  struct Point {
    int x;
    int y;
  };
  Point p{3, 4};

  int result = match(p)
               | on(
                   $(has<&Point::x, &Point::y>) >>
                       [](int x, int y) { return x + y; },
                   _ >> 0);

  EXPECT_EQ(result, 7);
}

TEST(PipelineMatch, DollarHasWithGuard) {
  struct Point {
    int x;
    int y;
  };
  Point p{3, 4};

  int result = match(p)
               | on(
                   $(has<&Point::x, &Point::y>)[(
                       [](int x, int y) { return x + y > 10; })]
                       >> [](int x, int y) { return x + y; },
                   $(has<&Point::x, &Point::y>) >>
                       [](int x, int y) { return x * y; },
                   _ >> 0);

  EXPECT_EQ(result, 12);
}

TEST(PipelineMatch, DollarHasMatchesStructuralBinding) {
  struct Point {
    int x;
    int y;
  };
  Point p{5, 6};

  int r1 = match(p)
           | on(
               $(has<&Point::x, &Point::y>) >>
                   [](int x, int y) { return x + y; },
               _ >> 0);

  int r2 = match(p)
           | on(
               $(has<&Point::x, &Point::y>) >>
                   [](int x, int y) { return x + y; },
               _ >> 0);

  EXPECT_EQ(r1, r2);
}

TEST(PipelineMatch, DollarIsBindsVariantAlternative) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(
                   $(is<int>()) >> [](int i) { return i * 2; },
                   _ >> 0);

  EXPECT_EQ(result, 84);
}

TEST(PipelineMatch, DollarIsWithGuard) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int result = match(v)
               | on(
                   $(is<int>())[_ > 100] >> [](int i) { return i; },
                   $(is<int>()) >> [](int i) { return -i; },
                   _ >> 0);

  EXPECT_EQ(result, -42);
}

TEST(PipelineMatch, DollarIsMatchesTypedBinding) {
  using V = std::variant<int, std::string>;
  V v     = 42;

  int r1 = match(v)
           | on($(is<int>()) >> [](int i) { return i * 2; }, _ >> 0);
  int r2 = match(v)
           | on($(is<int>()) >> [](int i) { return i * 2; }, _ >> 0);

  EXPECT_EQ(r1, r2);
}

TEST(PipelineMatch, DollarIsWithStringVariant) {
  using V = std::variant<int, std::string>;
  V v     = std::string("hello");

  auto result = match(v)
                | on(
                    $(is<std::string>()) >>
                        [](const std::string &s) {
                          return s + " world";
                        },
                    _ >> std::string("other"));

  EXPECT_EQ(result, "hello world");
}

// Cached and const case packs.
//
// PTN_ON and static_on cache their cases in a static. When no
// handler keeps state the cache is const, which lets the compiler
// treat the cases as constants. A stateful handler keeps a mutable
// cache.
namespace {
  struct CountingHandler {
    int calls = 0;
    int operator()() {
      return ++calls;
    }
  };

  int cached_stateless(int x) {
    return match(x) | PTN_ON(eq<1> >> 10, eq<2> >> 20, _ >> 0);
  }

  int cached_counting(int x) {
    return match(x) | PTN_ON(eq<1> >> CountingHandler{}, _ >> 0);
  }

  int static_on_counting(int x) {
    return match(x) | static_on([] {
             return on(eq<1> >> CountingHandler{}, _ >> 0);
           });
  }

  // Keeps no state, but its call operator is not const.
  struct NonConstCall {
    int operator()() {
      return 7;
    }
  };

  int cached_non_const_call(int x) {
    return match(x) | PTN_ON(eq<1> >> NonConstCall{}, _ >> 0);
  }

  constexpr auto k_cases = on(eq<1> >> 1, eq<2> >> 2, _ >> 0);
} // namespace

TEST(PipelineMatch, CachedStatelessCasesAreConst) {
  auto &cached = PTN_ON(eq<1> >> 1, _ >> 0);
  EXPECT_TRUE(
      std::is_const_v<std::remove_reference_t<decltype(cached)>>);

  auto &factory = static_on([] { return on(eq<1> >> 1, _ >> 0); });
  EXPECT_TRUE(
      std::is_const_v<std::remove_reference_t<decltype(factory)>>);

  EXPECT_EQ(cached_stateless(1), 10);
  EXPECT_EQ(cached_stateless(2), 20);
  EXPECT_EQ(cached_stateless(3), 0);
}

TEST(PipelineMatch, CachedStatefulHandlerKeepsItsState) {
  EXPECT_EQ(cached_counting(1), 1);
  EXPECT_EQ(cached_counting(1), 2);
  EXPECT_EQ(cached_counting(5), 0);
  EXPECT_EQ(cached_counting(1), 3);

  EXPECT_EQ(static_on_counting(1), 1);
  EXPECT_EQ(static_on_counting(1), 2);
}

TEST(PipelineMatch, CachedHandlerWithNonConstCallStillWorks) {
  EXPECT_EQ(cached_non_const_call(1), 7);
  EXPECT_EQ(cached_non_const_call(2), 0);
  EXPECT_EQ(match(1)
                | PTN_ON(
                    eq<1> >> []() mutable { return 3; }, _ >> 0),
            3);
}

TEST(PipelineMatch, ConstCasePackMatchesBorrowedAndOwnedSubjects) {
  int borrowed = 2;
  EXPECT_EQ(match(borrowed) | k_cases, 2);
  EXPECT_EQ(match(1) | k_cases, 1);
  EXPECT_EQ(match(7) | k_cases, 0);

  const auto words = on(
      $(is<std::string>()) >>
          [](const std::string &s) {
            return static_cast<int>(s.size());
          },
      is<int>() >> -1,
      _ >> 0);
  std::variant<int, std::string> v = std::string("four");
  EXPECT_EQ(match(v) | words, 4);
  EXPECT_EQ(match(std::variant<int, std::string>(3)) | words, -1);
}

TEST(PipelineMatch, HandlersKeepTheirStateAndReturnedReferences) {
  // A handler that a copy can stand for is called on a copy (#209).
  // One with state, or one returning a reference into itself, is
  // called where it is.
  auto counting = on(
      eq<1> >> [count = 0]() mutable { return ++count; }, _ >> 0);
  EXPECT_EQ(match(1) | counting, 1);
  EXPECT_EQ(match(1) | counting, 2);

  int  seen  = 0;
  auto cases = on(eq<1> >> [&seen] { ++seen; }, _ >> [] {});
  match(1) | cases;
  match(1) | cases;
  EXPECT_EQ(seen, 2);

  auto own = on(
      eq<1> >>
          [text = std::string("kept")]() -> const std::string & {
        return text;
      },
      _ >> []() -> const std::string & {
        static const std::string none;
        return none;
      });
  const std::string &ref = match(1) | own;
  EXPECT_EQ(ref, "kept");

  // Nor a pointer or view into it, valid while the cases are.
  auto data = on(
      eq<1> >>
          [buf = std::array<char, 4>{'a', 'b', 'c', 0}] {
            return buf.data();
          },
      _ >> static_cast<const char *>(nullptr));
  const char *text = match(1) | data;
  EXPECT_STREQ(text, "abc");
  auto view = on(
      eq<1> >>
          [buf = std::array<char, 3>{'x', 'y', 'z'}] {
            return std::string_view(buf.data(), buf.size());
          },
      _ >> std::string_view());
  EXPECT_EQ(match(1) | view, "xyz");
}
