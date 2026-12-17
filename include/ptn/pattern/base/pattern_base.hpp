#pragma once

// Base class and marker type for all Patternia patterns.
//
// This file provides the fundamental CRTP base class that all
// pattern types should inherit from, along with the marker tag type
// for pattern identification.

#include <cstddef>
#include <type_traits>
#include <utility>
#include "pattern_kind.hpp"

namespace ptn::detail::pat::detail {

  struct no_subpattern;

  template <typename T, typename SubPattern>
  struct type_is_pattern;

  template <std::size_t I, typename SubPattern>
  struct type_alt_pattern;

  template <typename T>
  struct is_factory;

  template <std::size_t I>
  struct alt_factory;

} // namespace ptn::detail::pat::detail

namespace ptn::detail::pat::base {

  // Maps the factory objects behind `is<T>` and `alt<I>` to the
  // canonical pattern types that the dispatch and diagnostic
  // analyses recognise. The factories carry no state, so slicing
  // them to the canonical type is safe.
  template <typename P>
  struct canonical_pattern {
    using type = P;
  };

  template <typename T>
  struct canonical_pattern<pat::detail::is_factory<T>> {
    using type = pat::detail::
        type_is_pattern<T, pat::detail::no_subpattern>;
  };

  template <std::size_t I>
  struct canonical_pattern<pat::detail::alt_factory<I>> {
    using type = pat::detail::
        type_alt_pattern<I, pat::detail::no_subpattern>;
  };

  template <typename P>
  using canonical_pattern_t = typename canonical_pattern<
      std::decay_t<P>>::type;

} // namespace ptn::detail::pat::base

namespace ptn::detail::pat::base {

  // Trait: true when T derives from pattern_base<...>.
  //
  // Detected via a nested type alias instead of a shared empty base
  // class: a common empty base prevents empty-base optimization
  // whenever one pattern holds another (in `tup`, `has`, `is<T>(p)`,
  // `some(p)`, combinators, or `std::tuple` under `libc++`), adding
  // leading padding that can defeat SROA.
  template <typename T, typename = void>
  struct has_pattern_tag : std::false_type {};

  template <typename T>
  struct has_pattern_tag<T, std::void_t<typename T::ptn_pattern_tag>>
      : std::true_type {};

  template <typename T>
  inline constexpr bool
      has_pattern_tag_v = has_pattern_tag<std::decay_t<T>>::value;

  // CRTP base class for all pattern types.
  //
  // Template parameter:
  //   Derived: The derived pattern type (CRTP).
  template <typename Derived>
  struct pattern_base {
    using ptn_pattern_tag = void;

    static constexpr pattern_kind kind = pattern_kind::unknown;

    // Forwards the match call to the derived implementation.
    template <typename Subject>
    constexpr bool match(Subject &&subj) const
        noexcept(noexcept(static_cast<const Derived *>(this)->match(
            std::forward<Subject>(subj)))) {
      return static_cast<const Derived *>(this)->match(
          std::forward<Subject>(subj));
    }
  };

} // namespace ptn::detail::pat::base
