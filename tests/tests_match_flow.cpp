#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <tuple>
#include <variant>

using namespace ptn;

struct ForwardingProbePattern
    : ptn::detail::pat::base::pattern_base<ForwardingProbePattern>,
      ptn::detail::pat::base::binding_pattern_base<
          ForwardingProbePattern> {
  static int lvalue_bind_calls;
  static int rvalue_bind_calls;

  template <typename Subject>
  constexpr bool match(const Subject &) const noexcept {
    return true;
  }

  auto bind(const int &subject) const {
    ++lvalue_bind_calls;
    return std::tuple<int>{subject};
  }

  auto bind(int &&subject) const {
    ++rvalue_bind_calls;
    return std::tuple<int>{subject};
  }
};

int ForwardingProbePattern::lvalue_bind_calls = 0;
int ForwardingProbePattern::rvalue_bind_calls = 0;

struct ZeroBindProbePattern
    : ptn::detail::pat::base::pattern_base<ZeroBindProbePattern>,
      ptn::detail::pat::base::binding_pattern_base<
          ZeroBindProbePattern> {
  // Counts bind() invocations for zero-bind cases.
  static int bind_calls;

  template <typename Subject>
  constexpr bool match(const Subject &) const noexcept {
    return true;
  }

  auto bind(const int &) const {
    ++bind_calls;
    return std::tuple<>{};
  }
};

int ZeroBindProbePattern::bind_calls = 0;

struct ConditionalProbePattern
    : ptn::detail::pat::base::pattern_base<ConditionalProbePattern>,
      ptn::detail::pat::base::binding_pattern_base<
          ConditionalProbePattern> {
  // Test-controlled match gate and bind counter for matrix
  // scenarios.
  static bool should_match;
  static int  bind_calls;

  template <typename Subject>
  constexpr bool match(const Subject &) const noexcept {
    return should_match;
  }

  auto bind(const int &subject) const {
    ++bind_calls;
    return std::tuple<int>{subject};
  }
};

bool ConditionalProbePattern::should_match = false;
int  ConditionalProbePattern::bind_calls   = 0;

namespace ptn::detail::pat::base {

  template <typename Subject>
  struct binding_args<::ForwardingProbePattern, Subject> {
    using type = std::tuple<int>;
  };

  template <typename Subject>
  struct binding_args<::ConditionalProbePattern, Subject> {
    using type = std::tuple<int>;
  };

  template <typename Subject>
  struct binding_args<::ZeroBindProbePattern, Subject> {
    using type = std::tuple<>;
  };

} // namespace ptn::detail::pat::base

TEST(MatchFlow, FallbackCaseCanBindSubject) {
  int x      = 7;
  int result = ptn::match(x)
               | ptn::on(
                   ptn::eq<>(1) >> 10,
                   ptn::$ >> [](int v) { return v * 2; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 14);
}

TEST(MatchFlow, WildcardCaseRunsFallbackHandler) {
  int x   = 9;
  int hit = 0;

  ptn::match(x)
      | ptn::on(
          ptn::eq<>(1) >> [&] { hit = 1; },
          ptn::_ >> [&] { hit = 2; });

  EXPECT_EQ(hit, 2);
}

TEST(MatchFlow, SubjectBindsAsLvalue) {
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ForwardingProbePattern{} >>
                       [](int v) { return v; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 11);
  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 1);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);
}

TEST(MatchFlow, GuardedCaseBindsOnlyOnceOnMatch) {
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ForwardingProbePattern{}[ptn::_ > 0] >>
                       [](int v) { return v; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 11);
  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 1);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);
}

TEST(MatchFlow, GuardedPathAvoidsManualDoubleBindSequence) {
  int x = 11;

  auto guarded = ForwardingProbePattern{}[ptn::_ > 0];

  // Simulate a naive two-step flow:
  // 1) guarded.match(x) -> inner.bind(x) inside guard evaluation
  // 2) guarded.bind(x)  -> bind again before handler invocation
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  if (guarded.match(x)) {
    auto bound = guarded.bind(x);
    (void) std::get<0>(bound);
  }

  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 2);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);

  // Current optimized engine path should bind only once on
  // guard-hit.
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  int result = ptn::match(x)
               | ptn::on(
                   ForwardingProbePattern{}[ptn::_ > 0] >>
                       [](int v) { return v; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 11);
  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 1);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);
}

TEST(MatchFlow, BindCountMatrixNoBindWhenPatternMisses) {
  ConditionalProbePattern::should_match = false;
  ConditionalProbePattern::bind_calls   = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ConditionalProbePattern{} >>
                       [](int) { return 1; },
                   ptn::_ >> 0);

  EXPECT_EQ(result, 0);
  EXPECT_EQ(ConditionalProbePattern::bind_calls, 0);
}

TEST(MatchFlow, BindCountMatrixOneBindWhenPatternMatches) {
  ConditionalProbePattern::should_match = true;
  ConditionalProbePattern::bind_calls   = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ConditionalProbePattern{} >>
                       [](int v) { return v; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 11);
  EXPECT_EQ(ConditionalProbePattern::bind_calls, 1);
}

TEST(MatchFlow, BindCountMatrixGuardMissBindsOnceThenFallback) {
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ForwardingProbePattern{}[ptn::_ > 100] >>
                       [](int) { return 1; },
                   ptn::_ >> 0);

  EXPECT_EQ(result, 0);
  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 1);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);
}

TEST(MatchFlow, BindCountMatrixGuardMissThenNextCaseAddsSecondBind) {
  ForwardingProbePattern::lvalue_bind_calls = 0;
  ForwardingProbePattern::rvalue_bind_calls = 0;

  int x      = 11;
  int result = ptn::match(x)
               | ptn::on(
                   ForwardingProbePattern{}[ptn::_ > 100] >>
                       [](int) { return -1; },
                   ForwardingProbePattern{} >>
                       [](int v) { return v; },
                   ptn::_ >> 0);

  EXPECT_EQ(result, 11);
  EXPECT_EQ(ForwardingProbePattern::lvalue_bind_calls, 2);
  EXPECT_EQ(ForwardingProbePattern::rvalue_bind_calls, 0);
}

TEST(MatchFlow, ZeroBindVariantStyleCaseSkipsBindInTypedEval) {
  // This case mirrors variant style "type-only match +
  // value/zero-arg handler".
  ZeroBindProbePattern::bind_calls = 0;

  int x      = 7;
  int result = ptn::match(x)
               | ptn::on(
                   ZeroBindProbePattern{} >> [] { return 42; },
                   ptn::_ >> -1);

  EXPECT_EQ(result, 42);
  // Fast path contract: zero-bind case should not call bind().
  EXPECT_EQ(ZeroBindProbePattern::bind_calls, 0);
}

TEST(MatchFlow, PipeOnUsesWildcardFallback) {
  int x = 3;

  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(1) >> 10,
                         ptn::eq<>(2) >> 20,
                         ptn::_ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(MatchFlow, PipeOnWildcardFallbackReturnsValue) {
  int x = 2;

  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(1) >> 10, ptn::_ >> 99);

  EXPECT_EQ(result, 99);
}

TEST(MatchFlow, PipeOnVariantGuardedThenSameAltPlainGuardHit) {
  using V = std::variant<int, std::string>;
  V v     = 123;

  int result = ptn::match(v)
               | ptn::on(ptn::$(ptn::is<int>())[ptn::_ > 100] >> 10,
                         ptn::is<int>() >> 1,
                         ptn::is<std::string>() >> 2,
                         ptn::_ >> 0);

  EXPECT_EQ(result, 10);
}

TEST(MatchFlow,
     PipeOnVariantGuardedThenSameAltPlainGuardMissFallsThrough) {
  using V = std::variant<int, std::string>;
  V v     = 7;

  int result = ptn::match(v)
               | ptn::on(ptn::$(ptn::is<int>())[ptn::_ > 100] >> 10,
                         ptn::is<int>() >> 1,
                         ptn::is<std::string>() >> 2,
                         ptn::_ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(MatchFlow,
     PipeOnVariantGuardedThenSameAltPlainDifferentAltUnaffected) {
  using V = std::variant<int, std::string>;
  V v     = std::string("ok");

  int result = ptn::match(v)
               | ptn::on(ptn::$(ptn::is<int>())[ptn::_ > 100] >> 10,
                         ptn::is<int>() >> 1,
                         ptn::is<std::string>() >> 2,
                         ptn::_ >> 0);

  EXPECT_EQ(result, 2);
}
