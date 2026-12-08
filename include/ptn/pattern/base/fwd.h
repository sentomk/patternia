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

namespace ptn::pat::base {

  using ptn::detail::pat::base::binding_pattern_base;
  using ptn::detail::pat::base::pattern_base;
  using ptn::detail::pat::base::pattern_kind;
  using ptn::detail::pat::base::pattern_tag;

  // Keep the customization points in their original namespace.
  // Built-in patterns specialize the defaults under ptn::detail.
  template <typename Pattern, typename Subject>
  struct binding_args
      : ptn::detail::pat::base::default_binding_args<Pattern,
                                                     Subject> {};

  template <typename Pattern, typename Subject>
  using binding_args_t = typename binding_args<Pattern,
                                               Subject>::type;

  template <typename Pattern, typename Subject>
  struct narrowed_subject
      : ptn::detail::pat::base::default_narrowed_subject<Pattern,
                                                         Subject> {};

  template <typename Pattern, typename Subject>
  using narrowed_subject_t = typename narrowed_subject<
      std::decay_t<Pattern>,
      Subject>::type;

} // namespace ptn::pat::base

namespace ptn::detail::pat::base {

  using ptn::pat::base::binding_args;
  using ptn::pat::base::binding_args_t;
  using ptn::pat::base::narrowed_subject;
  using ptn::pat::base::narrowed_subject_t;

} // namespace ptn::detail::pat::base
