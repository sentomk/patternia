#pragma once

// Public API and implementation for pattern combinators (`any(...)`,
// `all(...)`).
//
// This file provides non-binding composition patterns that combine
// multiple sub-patterns with OR/AND semantics.

#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/pattern/base/fwd.h"
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/plain_value.hpp"

namespace ptn::detail::pat {

  namespace detail {

    // Matches when any sub-pattern matches. This combinator never
    // contributes bindings; it is used only for control flow.
    template <typename... Patterns>
    struct any_pattern
        : base::pattern_base<any_pattern<Patterns...>> {
      std::tuple<Patterns...> patterns;

      template <typename... Ps,
                typename = std::enable_if_t<sizeof...(Ps)
                                            == sizeof...(Patterns)>>
      constexpr explicit any_pattern(Ps &&...ps)
          : patterns(std::forward<Ps>(ps)...) {
      }

      template <typename Subject>
      constexpr bool match(const Subject &subject) const {
        return std::apply(
            [&](const auto &...ps) {
              // Fold over || to preserve left-to-right short-circuit
              // evaluation.
              return (ps.match(subject) || ...);
            },
            patterns);
      }

      template <typename Subject>
      constexpr auto bind(const Subject & /*subject*/) const {
        return std::tuple<>{};
      }
    };

    // Matches only when every sub-pattern matches. Like any_pattern,
    // this combinator is non-binding.
    template <typename... Patterns>
    struct all_pattern
        : base::pattern_base<all_pattern<Patterns...>> {
      std::tuple<Patterns...> patterns;

      template <typename... Ps,
                typename = std::enable_if_t<sizeof...(Ps)
                                            == sizeof...(Patterns)>>
      constexpr explicit all_pattern(Ps &&...ps)
          : patterns(std::forward<Ps>(ps)...) {
      }

      template <typename Subject>
      constexpr bool match(const Subject &subject) const {
        return std::apply(
            [&](const auto &...ps) {
              // Fold over && to preserve left-to-right short-circuit
              // evaluation.
              return (ps.match(subject) && ...);
            },
            patterns);
      }

      template <typename Subject>
      constexpr auto bind(const Subject & /*subject*/) const {
        return std::tuple<>{};
      }
    };

  } // namespace detail

  // Returns a pattern that succeeds on the first matching
  // sub-pattern. A plain value argument is treated as lit(value).
  template <typename... Patterns>
  constexpr auto any(Patterns &&...patterns) {
    static_assert(
        sizeof...(Patterns) > 0,
        "[Patternia.any]: requires at least one sub-pattern.");
    static_assert(
        ((std::is_base_of_v<base::pattern_tag,
                            std::decay_t<Patterns>>
          || base::is_plain_value_v<Patterns>)
         && ...),
        "[Patternia.any]: every argument must be a pattern or a "
        "plain value (arithmetic, enumeration or string).");

    return detail::any_pattern<base::as_pattern_t<Patterns>...>(
        base::as_pattern(std::forward<Patterns>(patterns))...);
  }

  // Returns a pattern that succeeds only when every sub-pattern
  // matches. A plain value argument is treated as lit(value).
  template <typename... Patterns>
  constexpr auto all(Patterns &&...patterns) {
    static_assert(
        sizeof...(Patterns) > 0,
        "[Patternia.all]: requires at least one sub-pattern.");
    static_assert(
        ((std::is_base_of_v<base::pattern_tag,
                            std::decay_t<Patterns>>
          || base::is_plain_value_v<Patterns>)
         && ...),
        "[Patternia.all]: every argument must be a pattern or a "
        "plain value (arithmetic, enumeration or string).");

    return detail::all_pattern<base::as_pattern_t<Patterns>...>(
        base::as_pattern(std::forward<Patterns>(patterns))...);
  }

} // namespace ptn::detail::pat

namespace ptn::detail::pat::base {

  namespace detail {

    // Both operands must be patterns and neither may be a guard
    // predicate: `&&` / `||` between guard predicates keep their
    // existing pred_and / pred_or meaning.
    template <typename L, typename R>
    inline constexpr bool pattern_pair_v =
        std::is_base_of_v<pattern_tag, std::decay_t<L>>
        && std::is_base_of_v<pattern_tag, std::decay_t<R>>
        && !pat::traits::is_guard_predicate_v<std::decay_t<L>>
        && !pat::traits::is_guard_predicate_v<std::decay_t<R>>;

    // A pattern on the left and a plain value on the right, which
    // any / all treat as lit(value): `lit(' ') || '\n'`. Only the
    // right operand may be a plain value.
    template <typename L, typename R>
    inline constexpr bool
        pattern_value_pair_v = std::is_base_of_v<pattern_tag,
                                                 std::decay_t<L>>
                               && !pat::traits::is_guard_predicate_v<
                                   std::decay_t<L>>
                               && is_plain_value_v<R>;

    template <typename L, typename R>
    inline constexpr bool
        combinable_v = pattern_pair_v<L, R>
                       || pattern_value_pair_v<L, R>;

  } // namespace detail

  // Operator sugar: `a || b` is equivalent to `any(a, b)`.
  //
  // Declared in ptn::detail::pat::base so ADL finds it for every
  // pattern via the shared pattern_base base class (concrete
  // patterns live in ptn::detail::pat::detail, and ADL does not
  // ascend namespaces).
  //
  // NOTE: `>>` binds tighter than `||`, so parenthesize the
  // pattern in a case: `(lit(1) || lit(2)) >> handler`.
  template <typename L,
            typename R,
            std::enable_if_t<detail::combinable_v<L, R>, int> = 0>
  constexpr auto operator||(L &&l, R &&r) {
    return pat::any(std::forward<L>(l), std::forward<R>(r));
  }

  // Operator sugar: `a && b` is equivalent to `all(a, b)`.
  //
  // NOTE: `>>` binds tighter than `&&`, so parenthesize the
  // pattern in a case: `(p && q) >> handler`.
  template <typename L,
            typename R,
            std::enable_if_t<detail::combinable_v<L, R>, int> = 0>
  constexpr auto operator&&(L &&l, R &&r) {
    return pat::all(std::forward<L>(l), std::forward<R>(r));
  }

  template <typename... Patterns, typename Subject>
  struct default_binding_args<pat::detail::any_pattern<Patterns...>,
                              Subject> {
    using type = std::tuple<>;
  };

  template <typename... Patterns, typename Subject>
  struct default_binding_args<pat::detail::all_pattern<Patterns...>,
                              Subject> {
    using type = std::tuple<>;
  };

} // namespace ptn::detail::pat::base
