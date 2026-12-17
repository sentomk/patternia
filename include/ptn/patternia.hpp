// IWYU pragma: begin_exports

#pragma once

// The single-entry-point header for the Patternia library.
//
// Include this file to get access to all of Patternia's core pattern
// matching capabilities, including value, type, and structural
// patterns, as well as the DSL operators and core matching
// functions.
//
// This is the recommended way to use Patternia.

// --- Core Framework ---
// The fundamental CRTP base and traits.
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/base/pattern_kind.hpp"

// --- Core Matching Logic ---
// Provides the main entry-point functions.
#include "ptn/core/engine/match.hpp"

// --- DSL Operators ---
// Enables the use of `&&`, `||`, `!` for pattern composition.
#include "ptn/core/dsl/ops.hpp"
#include "ptn/core/dsl/to.hpp"

// --- All Pattern Modules ---
// Includes all public pattern factories.
#include "ptn/pattern/lit.hpp"             // eq
#include "ptn/pattern/bind.hpp"            // $, $(...)
#include "ptn/pattern/wildcard.hpp"        // wildcard
#include "ptn/pattern/modifiers/guard.hpp" // guard
#include "ptn/pattern/structural.hpp"      // has
#include "ptn/pattern/combinator.hpp"      // any/all
#include "ptn/pattern/type.hpp"            // is<T>, alt<I>
#include "ptn/pattern/nullable.hpp"        // some, none
#include "ptn/pattern/tuple.hpp"           // tup
#include "ptn/pattern/negation.hpp"        // neg
#include "ptn/pattern/wildcard_guard.hpp"  // _[cond]
#include "ptn/pattern/eq.hpp"              // eq<V>(p), eq<>(p)
#include "ptn/pattern/range.hpp"           // range<L, H>

namespace ptn {
  // Imports DSL operators.
  using ptn::detail::core::dsl::ops::operator>>;
  using ptn::detail::core::common::bad_domain;
  using ptn::detail::core::dsl::to;
  using ptn::detail::core::dsl::detail::on;
  using ptn::detail::core::dsl::detail::within;

  using ptn::detail::pat::eq;
  using ptn::detail::pat::range;

  using ptn::detail::pat::bnd;
#ifndef PTN_NO_DOLLAR
  using ptn::detail::pat::$;
#endif

  using ptn::detail::pat::_;

  // Guard utilities.
  using ptn::detail::pat::mod::operator&&;
  using ptn::detail::pat::mod::operator||;

  // Structural matching utilities.
  using ptn::detail::pat::_ign;
  using ptn::detail::pat::all;
  using ptn::detail::pat::any;
  using ptn::detail::pat::has;

  // Type-pattern utilities (variable templates).
  using ptn::detail::pat::alt;
  using ptn::detail::pat::is;
  using ptn::detail::pat::none;
  using ptn::detail::pat::some;
  using ptn::detail::pat::tup;

  // Negation pattern utility.
  using ptn::detail::pat::neg;

} // namespace ptn

// The names meant to be written without the `ptn::` prefix:
//
//   using namespace ptn::unqualified;
//   ptn::match(x) | on(ptn::is<int> >> 1, $[_ > 0] >> f, _ >> 0);
//
// Every other name, `ptn::match` and each pattern included, keeps
// the prefix: a local variable or parameter with the same name would
// shadow it, and an unqualified `match(x)` can also find a `match`
// function in the namespace of x's type.
namespace ptn::unqualified {
  using ptn::_;
  using ptn::bnd;
  using ptn::on;
#ifndef PTN_NO_DOLLAR
  using ptn::$;
#endif
} // namespace ptn::unqualified

// Optional sugar for the statically cached `on(...)` factory form.
//
// Builds the cases on first use and caches them in a function-local
// static, so there is no construction cost on later evaluations.
// When no handler keeps state, the cache is const and the compiler
// can treat the cases as constants.
//
// The factory is a constexpr local, so the static is initialized
// from a constant expression whenever the cases allow it and needs
// no initialization guard.
#ifndef PTN_ON
#define PTN_ON(...)                                                 \
  ([]() -> auto & {                                                 \
    constexpr auto _ptn_make = [] {                                 \
      return ::ptn::on(__VA_ARGS__);                                \
    };                                                              \
    static ::ptn::detail::core::engine::detail::cached_cases_t<     \
        decltype(_ptn_make())>                                      \
        _ptn_cases = _ptn_make();                                   \
    return _ptn_cases;                                              \
  }())
#endif

// IWYU pragma: end_exports
