#pragma once

// `ptn::range<L, H>`: an integer in the half-open interval [L, H).

#include <tuple>
#include <type_traits>

#include "ptn/pattern/base/pattern_base.hpp"

namespace ptn::detail::pat::detail {

  template <typename T>
  inline constexpr bool is_integer_v = std::is_integral_v<T>
                                       && !std::is_same_v<T, bool>;

  // a < b for integers of any two types, by value: neither is
  // converted to the other's signedness first. Both sides of `|` and
  // `&` are evaluated: with constant bounds, a short circuit would
  // leave a branch that never runs. They are ints, not bools, for
  // -Wbitwise-instead-of-logical.
  template <typename A, typename B>
  constexpr bool int_less(A a, B b) noexcept {
    if constexpr (std::is_signed_v<A> == std::is_signed_v<B>)
      return a < b;
    else if constexpr (std::is_signed_v<A>)
      return static_cast<bool>(
          static_cast<int>(a < 0)
          | static_cast<int>(static_cast<std::make_unsigned_t<A>>(a)
                             < b));
    else
      return static_cast<bool>(
          static_cast<int>(b >= 0)
          & static_cast<int>(
              a < static_cast<std::make_unsigned_t<B>>(b)));
  }

  // x is in [L, H).
  template <auto L, auto H, typename X>
  constexpr bool in_interval(const X &x) noexcept {
    return static_cast<bool>(
        static_cast<int>(!detail::int_less(x, L))
        & static_cast<int>(detail::int_less(x, H)));
  }

  // L and H are integers of one type, and L < H. Instantiating it
  // reports what is wrong.
  template <auto L, auto H, bool Integers>
  struct interval_ordered : std::false_type {};
  template <auto L, auto H>
  struct interval_ordered<L, H, true> : std::bool_constant<(L < H)> {
  };

  template <auto L, auto H>
  struct interval_check {
    static constexpr bool
        integers = is_integer_v<decltype(L)>
                   && std::is_same_v<decltype(L), decltype(H)>;
    static_assert(
        integers,
        "[Patternia.range]: the bounds L and H of range<L, H> "
        "and within<L, H> are integers of the same type.");
    static constexpr bool
        valid = interval_ordered<L, H, integers>::value;
    static_assert(
        !integers || valid,
        "[Patternia.range]: range<L, H> and within<L, H> are "
        "half-open, [L, H): L must be less than H.");
  };

  // interval_check, a base, reports invalid bounds.
  template <auto L, auto H>
  struct range_pattern : base::pattern_base<range_pattern<L, H>>,
                         interval_check<L, H> {
    template <typename X>
    constexpr bool match(const X &x) const noexcept {
      static_assert(
          is_integer_v<X>,
          "[Patternia.range]: range<L, H> matches an integer "
          "subject.");
      if constexpr (is_integer_v<X>)
        return detail::in_interval<L, H>(x);
      else
        return false;
    }

    template <typename X>
    constexpr auto bind(const X &) const noexcept {
      return std::tuple<>{};
    }
  };

} // namespace ptn::detail::pat::detail

namespace ptn::detail::pat {
  template <auto L, auto H>
  inline constexpr detail::range_pattern<L, H> range{};
} // namespace ptn::detail::pat
