#pragma once

#include <cstdint>
#include <type_traits>

// Forward declarations for Patternia Pattern Base Layer.

namespace ptn::detail::pat::base {

  // Pattern identification base
  struct pattern_tag;

  // The CRTP base class for all pattern implementations
  template <typename Derived>
  struct pattern_base;

  // Pattern identification base
  enum class pattern_kind : std::uint8_t;

  template <typename Derived>
  struct binding_pattern_base;

  template <typename Pattern, typename Subject>
  struct default_binding_args;

  template <typename Pattern, typename Subject>
  struct default_narrowed_subject;

} // namespace ptn::detail::pat::base

namespace ptn::detail::pat::base {

  // The bindings and the narrowed subject of a pattern. Each pattern
  // specializes the defaults; a probe pattern in a test may
  // specialize these directly.
  template <typename Pattern, typename Subject>
  struct binding_args : default_binding_args<Pattern, Subject> {};

  template <typename Pattern, typename Subject>
  using binding_args_t = typename binding_args<Pattern,
                                               Subject>::type;

  template <typename Pattern, typename Subject>
  struct narrowed_subject
      : default_narrowed_subject<Pattern, Subject> {};

  template <typename Pattern, typename Subject>
  using narrowed_subject_t = typename narrowed_subject<
      std::decay_t<Pattern>,
      Subject>::type;

} // namespace ptn::detail::pat::base
