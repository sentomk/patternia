#pragma once

#include <cstddef>
#include <type_traits>

namespace ptn::detail::pat::mod {

  // Internal placeholder node for the Nth bound value.
  template <std::size_t I>
  struct arg_t {
    static constexpr std::size_t index = I;
  };

  // Dependent false for static_assert inside templates.
  template <typename>
  struct dependent_false : std::false_type {};

  // Computes the largest binding position referenced by an
  // expression.
  template <typename E>
  struct max_arg_index;

} // namespace ptn::detail::pat::mod
