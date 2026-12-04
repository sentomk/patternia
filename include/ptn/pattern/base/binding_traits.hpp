#pragma once

// Binding contract registration for Patternia patterns.
//
// This file provides the default binding contract that all patterns
// can optionally specialize. Each pattern implementation file should
// define its binding_args specialization to declare what values it
// binds.
//
// Default: patterns bind no values (empty tuple).

#include <tuple>
#include <type_traits>

namespace ptn::pat::base {

  // Default binding contract: patterns bind nothing.
  template <typename Pattern, typename Subject>
  struct binding_args {
    using type = std::tuple<>;
  };

  // Convenience alias template for binding_args<Pattern,
  // Subject>::type.
  template <typename Pattern, typename Subject>
  using binding_args_t = typename binding_args<Pattern,
                                               Subject>::type;

  // Narrowed value passed to a handler when a pattern binds nothing
  // and the handler is not callable with zero arguments.
  //
  // Callers supply `const T &` for a borrowed subject and `T &&` (or
  // `const T &&`) for an owned subject. By default the narrowed
  // value is the subject itself; narrowing patterns such as `is<T>`
  // and `alt<I>` specialize this trait to expose the matched
  // alternative.
  template <typename Pattern, typename Subject>
  struct narrowed_subject {
    using type = Subject;

    static constexpr Subject get(Subject subject) noexcept {
      return static_cast<Subject>(subject);
    }
  };

  template <typename Pattern, typename Subject>
  using narrowed_subject_t = typename narrowed_subject<
      std::decay_t<Pattern>,
      Subject>::type;

} // namespace ptn::pat::base
