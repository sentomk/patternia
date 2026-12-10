#pragma once

// Tuple pattern: `tup(ps...)` (experimental).
//
// Matches a tuple-like subject element by element: std::tuple,
// std::pair, std::array, or any type that provides std::tuple_size
// and get<I>, as for structured bindings.

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/core/common/diagnostics.hpp"
#include "ptn/pattern/base/binding_base.hpp"
#include "ptn/pattern/base/fwd.h"
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/plain_value.hpp"

namespace ptn::detail::pat::detail {

  // A type is tuple-like when std::tuple_size<T> has a value.
  template <typename T, typename = void>
  struct is_tuple_like : std::false_type {};
  template <typename T>
  struct is_tuple_like<
      T,
      std::void_t<decltype(std::tuple_size<T>::value)>>
      : std::true_type {};

  // N elements, or no tuple-like shape at all.
  template <typename T,
            std::size_t N,
            bool = is_tuple_like<T>::value>
  struct has_tuple_size : std::false_type {};
  template <typename T, std::size_t N>
  struct has_tuple_size<T, N, true>
      : std::bool_constant<std::tuple_size<T>::value == N> {};

  template <std::size_t I, typename T, typename = void>
  struct has_member_get : std::false_type {};
  template <std::size_t I, typename T>
  struct has_member_get<
      I,
      T,
      std::void_t<decltype(std::declval<T>().template get<I>())>>
      : std::true_type {};

  // Element I, looked up as a structured binding does: a member
  // get<I>() when there is one, otherwise get<I>(t) found by
  // argument-dependent lookup.
  template <std::size_t I, typename T>
  constexpr decltype(auto) tuple_get(T &&t) {
    if constexpr (has_member_get<I, T>::value) {
      return std::forward<T>(t).template get<I>();
    }
    else {
      using std::get;
      return get<I>(std::forward<T>(t));
    }
  }

  // The subject has exactly N elements. Reported once, from the
  // first place that instantiates the check.
  template <typename Subject, std::size_t N>
  constexpr void static_assert_tuple_shape() {
    constexpr bool tuple_like = is_tuple_like<Subject>::value;
    static_assert(
        tuple_like,
        "[Patternia.tup]: tup(...) needs a tuple-like subject, such "
        "as "
        "std::tuple, std::pair, std::array, or a type with "
        "std::tuple_size and get<I>. Tip: use has<...>(...) for the "
        "members of a struct.");
    if constexpr (tuple_like) {
      static_assert(
          std::tuple_size<Subject>::value == N,
          "[Patternia.tup]: tup(...) takes exactly one subpattern "
          "per "
          "element of the subject. Tip: write _ for an element that "
          "may hold any value.");
    }
  }

  // Empty base for a tuple pattern whose subpatterns bind nothing.
  struct tuple_non_binding_base {};

  // `tup(ps...)`: matches when each element matches its subpattern,
  // in order. Binds the bindings of the subpatterns, concatenated
  // left to right. It is a binding pattern, and so takes a guard,
  // when any subpattern binds.
  template <typename... Ps>
  struct tuple_pattern
      : base::pattern_base<tuple_pattern<Ps...>>,
        std::conditional_t<
            (traits::is_binding_pattern_v<Ps> || ...),
            base::binding_pattern_base<tuple_pattern<Ps...>>,
            tuple_non_binding_base> {
    std::tuple<Ps...> subpatterns;

    constexpr explicit tuple_pattern(std::tuple<Ps...> subs)
        : subpatterns(std::move(subs)) {
    }

    // A subject of another shape gets the library diagnostic only:
    // the element accesses below are not instantiated for it.
    template <typename Subject>
    static constexpr bool
        fits = has_tuple_size<Subject, sizeof...(Ps)>::value;

    template <typename Subject>
    constexpr bool match(const Subject &subject) const {
      static_assert_tuple_shape<Subject, sizeof...(Ps)>();
      if constexpr (fits<Subject>) {
        return match_elements(subject,
                              std::index_sequence_for<Ps...>{});
      }
      else {
        return false;
      }
    }

    template <typename Subject>
    constexpr auto bind(const Subject &subject) const {
      static_assert_tuple_shape<Subject, sizeof...(Ps)>();
      if constexpr (fits<Subject>) {
        return bind_elements(subject,
                             std::index_sequence_for<Ps...>{});
      }
      else {
        return std::tuple<>{};
      }
    }

  private:
    template <typename Subject, std::size_t... I>
    constexpr bool match_elements(const Subject &subject,
                                  std::index_sequence<I...>) const {
      return (std::get<I>(subpatterns).match(tuple_get<I>(subject))
              && ...);
    }

    template <typename Subject, std::size_t... I>
    constexpr auto bind_elements(const Subject &subject,
                                 std::index_sequence<I...>) const {
      return std::tuple_cat(
          std::get<I>(subpatterns).bind(tuple_get<I>(subject))...);
    }
  };

} // namespace ptn::detail::pat::detail

namespace ptn::detail::pat {

  // Matches a tuple-like subject element by element. A plain value
  // is treated as lit(value): tup(0, _).
  template <typename... Ps>
  constexpr auto tup(Ps &&...ps) {
    using pattern_t = detail::tuple_pattern<
        base::canonical_pattern_t<base::as_pattern_t<Ps>>...>;
    return pattern_t(
        std::tuple<
            base::canonical_pattern_t<base::as_pattern_t<Ps>>...>(
            base::canonical_pattern_t<base::as_pattern_t<Ps>>(
                base::as_pattern(std::forward<Ps>(ps)))...));
  }

} // namespace ptn::detail::pat

namespace ptn::detail::pat::base {

  // A tuple pattern binds what its subpatterns bind, in order.
  template <typename... Ps, typename Subject>
  struct default_binding_args<pat::detail::tuple_pattern<Ps...>,
                              Subject> {
    using type = decltype(std::declval<const pat::detail::
                                           tuple_pattern<Ps...> &>()
                              .bind(
                                  std::declval<const Subject &>()));
  };

} // namespace ptn::detail::pat::base
