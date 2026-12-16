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
#include "ptn/pattern/lit.hpp"             // lit, val, lit_ci
#include "ptn/pattern/bind.hpp"            // $, $(...)
#include "ptn/pattern/wildcard.hpp"        // wildcard
#include "ptn/pattern/modifiers/guard.hpp" // guard
#include "ptn/pattern/structural.hpp"      // has
#include "ptn/pattern/combinator.hpp"      // any/all
#include "ptn/pattern/type.hpp"            // is<T>, alt<I>
#include "ptn/pattern/nullable.hpp"        // some, none
#include "ptn/pattern/tuple.hpp"           // tup
#include "ptn/pattern/pred.hpp"            // pred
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
  using ptn::detail::pat::lit_ci;
  using ptn::detail::pat::range;

  using ptn::detail::pat::bnd;
#ifndef PTN_NO_DOLLAR
  using ptn::detail::pat::$;
#endif

  using ptn::detail::pat::_;

  // Guard utilities.
  using ptn::detail::pat::mod::operator&&;
  using ptn::detail::pat::mod::operator||;
  using ptn::detail::pat::mod::rng;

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

  // Predicate pattern utility.
  using ptn::detail::pat::pred;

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

// PTN_BIND(Type, member0, member1, ...)
//
// Deprecated, removed in v1.0. Use member subpatterns
// such as has<&Point::x, &Point::y>(0, 0), or bind members with
// ($, $) and pass a lambda guard or handler.
//
// Declares member-anchored named placeholders for use in guard
// expressions attached to has<...>. Each name must designate a
// non-static data member of Type: the macro expands name to
// constexpr member_t<&Type::name>. Declarations are valid at
// namespace or block scope.
//
// Inside a guard, names resolve to the position of their member
// in the has<...> member list at compile time. They follow
// members, not positions, so the order of member pointers in
// has<...> does not matter.
//
// A misspelled member name fails at the PTN_BIND line, and a name
// used with a has<...> that does not list its member fails a
// static_assert.
//
// Supports 1 to 10 member names.
//
// Implementation notes:
// - PTN_BIND_DECL declares a single named placeholder.
// - PTN_BIND_N is defined by chaining: it expands to
//   PTN_BIND_{N-1} plus one more declaration, so adding a new
//   arity only costs one short macro instead of a full rewrite.
// The static storage duration lets block-scope declarations appear
// inside PTN_ON's captureless caching lambda: only automatic
// variables require captures; statics do not.
#define PTN_BIND_DECL(Type, name)                                   \
  static constexpr ::ptn::detail::pat::mod::member_t<&Type::name>   \
      name [[deprecated(                                            \
          "[Patternia.PTN_BIND]: deprecated, "                      \
          "removed in v1.0. Use member subpatterns instead, "       \
          "e.g. has<&Point::x, &Point::y>($, $).")]]{};

#define PTN_BIND_1(Type, m0) PTN_BIND_DECL(Type, m0)

#define PTN_BIND_2(Type, m0, m1)                                    \
  PTN_BIND_EXPAND(PTN_BIND_1(Type, m0))                             \
  PTN_BIND_DECL(Type, m1)

#define PTN_BIND_3(Type, m0, m1, m2)                                \
  PTN_BIND_EXPAND(PTN_BIND_2(Type, m0, m1))                         \
  PTN_BIND_DECL(Type, m2)

#define PTN_BIND_4(Type, m0, m1, m2, m3)                            \
  PTN_BIND_EXPAND(PTN_BIND_3(Type, m0, m1, m2))                     \
  PTN_BIND_DECL(Type, m3)

#define PTN_BIND_5(Type, m0, m1, m2, m3, m4)                        \
  PTN_BIND_EXPAND(PTN_BIND_4(Type, m0, m1, m2, m3))                 \
  PTN_BIND_DECL(Type, m4)

#define PTN_BIND_6(Type, m0, m1, m2, m3, m4, m5)                    \
  PTN_BIND_EXPAND(PTN_BIND_5(Type, m0, m1, m2, m3, m4))             \
  PTN_BIND_DECL(Type, m5)

#define PTN_BIND_7(Type, m0, m1, m2, m3, m4, m5, m6)                \
  PTN_BIND_EXPAND(PTN_BIND_6(Type, m0, m1, m2, m3, m4, m5))         \
  PTN_BIND_DECL(Type, m6)

#define PTN_BIND_8(Type, m0, m1, m2, m3, m4, m5, m6, m7)            \
  PTN_BIND_EXPAND(PTN_BIND_7(Type, m0, m1, m2, m3, m4, m5, m6))     \
  PTN_BIND_DECL(Type, m7)

#define PTN_BIND_9(Type, m0, m1, m2, m3, m4, m5, m6, m7, m8)        \
  PTN_BIND_EXPAND(PTN_BIND_8(Type, m0, m1, m2, m3, m4, m5, m6, m7)) \
  PTN_BIND_DECL(Type, m8)

#define PTN_BIND_10(Type, m0, m1, m2, m3, m4, m5, m6, m7, m8, m9)   \
  PTN_BIND_EXPAND(                                                  \
      PTN_BIND_9(Type, m0, m1, m2, m3, m4, m5, m6, m7, m8))         \
  PTN_BIND_DECL(Type, m9)

#define PTN_BIND_PICK(                                              \
    _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, NAME, ...)             \
  NAME

// Extra indirection layers for MSVC traditional preprocessor
// compatibility. Without these, MSVC treats __VA_ARGS__ as a single
// token when forwarding between macros, breaking the count dispatch
// and the final macro invocation.
#define PTN_BIND_EXPAND(...) __VA_ARGS__
#define PTN_BIND_DISPATCH(Macro, Type, ...)                         \
  PTN_BIND_EXPAND(Macro(Type, __VA_ARGS__))

#ifndef PTN_BIND
#define PTN_BIND(Type, ...)                                         \
  PTN_BIND_DISPATCH(PTN_BIND_EXPAND(PTN_BIND_PICK(__VA_ARGS__,      \
                                                  PTN_BIND_10,      \
                                                  PTN_BIND_9,       \
                                                  PTN_BIND_8,       \
                                                  PTN_BIND_7,       \
                                                  PTN_BIND_6,       \
                                                  PTN_BIND_5,       \
                                                  PTN_BIND_4,       \
                                                  PTN_BIND_3,       \
                                                  PTN_BIND_2,       \
                                                  PTN_BIND_1)),     \
                    Type,                                           \
                    __VA_ARGS__)
#endif

// IWYU pragma: end_exports
