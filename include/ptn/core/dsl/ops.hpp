#pragma once

// DSL operators for building case expressions and composing
// patterns.
//
// This header provides operator overloads that enable Patternia's
// intuitive domain-specific language for pattern matching,
// particularly the >> operator for creating case expressions.

#include <string_view>
#include <type_traits>
#include <utility>

#include "ptn/core/common/common_traits.hpp"
#include "ptn/core/dsl/detail/case_expr_impl.hpp"
#include "ptn/core/dsl/detail/expression_handler.hpp"
#include "ptn/core/dsl/detail/piped_handler.hpp"
#include "ptn/pattern/lit.hpp"
#include "ptn/pattern/plain_value.hpp"

namespace ptn::detail::pat::base {

  // Operator overloads.

  // Pattern >> Handler / Pattern >> Value operator.
  //
  // Creates case expressions by connecting patterns with handlers or
  // values. Supports three distinct modes:
  //
  // 1. Value mode: If Handler is a value type (int, enum, string,
  // etc.),
  //    constructs a value-handler that ignores bound arguments and
  //    always returns that value. Enables syntax like `pattern >>
  //    42`.
  //
  // 2. Handler mode: If Handler is invocable (function, lambda,
  // etc.),
  //    treats it as a proper handler that receives bound arguments.
  //    Enables syntax like `pattern >> [](auto x) { return x * 2;
  //    }`.
  //
  // 3. Expression mode: placeholder expressions are evaluated on
  //    the pattern's bindings, as in `$ >> _ * 2 + 1`.
  //
  // This distinction prevents parameterized lambdas from being
  // misidentified as values, avoiding closure type issues in
  // std::common_type_t resolution. The operator lives in
  // `ptn::detail::pat::base` so ADL can find it for built-in
  // patterns even when user code stays fully qualified and does not
  // add `using namespace ptn;`.
  template <
      typename Pattern,
      typename Handler,
      std::enable_if_t<std::is_base_of_v<pat::base::pattern_tag,
                                         std::decay_t<Pattern>>,
                       int> = 0>
  constexpr auto operator>>(Pattern &&pattern, Handler &&handler) {
    // `is<T>` and `alt<I>` are stored as their canonical_pattern
    // type so that dispatch and diagnostics recognize them.
    using P = pat::base::canonical_pattern_t<Pattern>;
    using H = std::decay_t<Handler>;

    if constexpr (traits::is_arg_expr_v<H>
                  || traits::is_guard_predicate_v<H>) {
      auto
          expression = core::dsl::detail::make_expression_handler<P>(
              std::forward<Handler>(handler));
      return core::dsl::detail::case_expr<P, decltype(expression)>{
          P(std::forward<Pattern>(pattern)), std::move(expression)};
    }
    else if constexpr (core::traits::detail::is_value_like_v<H>) {
      // Value Mode: Pattern >> Value syntax sugar
      using value_handler_t = core::dsl::detail::value_handler<H>;

      return core::dsl::detail::case_expr<P, value_handler_t>{
          P(std::forward<Pattern>(pattern)),
          value_handler_t{std::forward<Handler>(handler)}};
    }
    else {
      // Handler Mode: Pattern >> Handler
      return core::dsl::detail::case_expr<P, H>{
          P(std::forward<Pattern>(pattern)),
          std::forward<Handler>(handler)};
    }
  }

  // Implicit literal wrapping: Value >> Handler.
  //
  // When the left operand is not a pattern but is a value-like type
  // (arithmetic, enum, string literal, etc.), it is automatically
  // wrapped in lit() to form a literal pattern. This enables concise
  // syntax like:
  //   42 >> handler
  //   "hello" >> handler
  //
  // The constraint excludes callables (lambdas, function pointers)
  // to prevent accidental capture.
  template <typename Value,
            typename Handler,
            std::enable_if_t<is_plain_value_v<Value>, int> = 0>
  constexpr auto operator>>(Value &&value, Handler &&handler) {
    return pat::lit(std::forward<Value>(value))
           >> std::forward<Handler>(handler);
  }

} // namespace ptn::detail::pat::base

namespace ptn::detail::core::dsl::ops {

  using ptn::detail::pat::base::operator>>;
  using ptn::detail::core::dsl::detail::operator|;

} // namespace ptn::detail::core::dsl::ops
