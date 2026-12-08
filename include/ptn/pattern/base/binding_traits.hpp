#pragma once

// Binding contract registration for Patternia patterns.
//
// This file provides the default binding contract that all patterns
// can optionally specialize. Each pattern implementation file should
// specialize default_binding_args to declare what values it
// binds.
//
// Default: patterns bind no values (empty tuple).

#include <tuple>
#include "ptn/pattern/base/fwd.h"

namespace ptn::detail::pat::base {

  // Default binding contract: patterns bind nothing.
  template <typename Pattern, typename Subject>
  struct default_binding_args {
    using type = std::tuple<>;
  };

  // Narrowed value passed to a handler when a pattern binds nothing
  // and the handler is not callable with zero arguments.
  //
  // Callers supply `const T &` for a borrowed subject and `T &&` (or
  // `const T &&`) for an owned subject. By default the narrowed
  // value is the subject itself; narrowing patterns such as `is<T>`
  // and `alt<I>` specialize this trait to expose the matched
  // alternative.
  template <typename Pattern, typename Subject>
  struct default_narrowed_subject {
    using type = Subject;

    static constexpr Subject get(Subject subject) noexcept {
      return static_cast<Subject>(subject);
    }
  };

} // namespace ptn::detail::pat::base
