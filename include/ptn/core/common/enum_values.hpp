#pragma once

// The enumerators of a one-byte enumeration: a template argument
// prints as a name (`Coin::Dime`) only if it is one, so every value
// is tried. Unrecognized compiler output lists none.

#include <cstddef>
#include <limits>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace ptn::detail::core::common::detail::enums {

  constexpr bool is_identifier(std::string_view s) {
    if (s.empty() || (s[0] >= '0' && s[0] <= '9'))
      return false;
    for (char c : s)
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9') || c == '_'))
        return false;
    return true;
  }

  // The value ends at the last `]` (GCC, Clang) or `>(` (MSVC). Only
  // an enumerator ends in an identifier: `Ok` in `<unnamed>::S::Ok`,
  // never in `(ns::S)9`.
  template <auto V>
  constexpr bool prints_as_name() {
#if defined(__clang__) || defined(__GNUC__)
    constexpr std::string_view text = __PRETTY_FUNCTION__,
                               mark = "V = ", end = "]";
#elif defined(_MSC_VER)
    constexpr std::string_view text = __FUNCSIG__,
                               mark = "prints_as_name<", end = ">(";
#else
    constexpr std::string_view text = "", mark = "", end = "";
#endif
    std::size_t at = mark.empty() ? text.npos : text.find(mark);
    if (at == text.npos)
      return false;
    at += mark.size();
    const std::size_t last = text.rfind(end);
    if (last == text.npos || last < at)
      return false;
    std::string_view value = text.substr(at, last - at);
    std::size_t      colon = value.rfind(':');
    return is_identifier(
        colon == value.npos ? value : value.substr(colon + 1));
  }

  enum class probe : unsigned char {
    known = 1
  };
  inline constexpr bool
      recognized = prints_as_name<probe::known>()
                   && !prints_as_name<static_cast<probe>(2)>();

  template <typename E,
            std::size_t I,
            typename U = std::underlying_type_t<E>>
  inline constexpr E nth_candidate = static_cast<E>(static_cast<U>(
      static_cast<long long>(std::numeric_limits<U>::min()) + I));

  template <typename E, std::size_t I, E V = nth_candidate<E, I>>
  using found_t = std::conditional_t<
      prints_as_name<V>(),
      std::tuple<std::integral_constant<E, V>>,
      std::tuple<>>;

  template <typename E, std::size_t... I>
  auto scan(std::index_sequence<I...>)
      -> decltype(std::tuple_cat(std::declval<found_t<E, I>>()...));

  template <typename E, typename = void>
  struct one_byte : std::false_type {};
  template <typename E>
  struct one_byte<E, std::enable_if_t<std::is_enum_v<E>>>
      : std::bool_constant<sizeof(std::underlying_type_t<E>) == 1> {
  };

  // E's distinct enumerator values, as integral_constants.
  template <typename E, bool = one_byte<E>::value && recognized>
  struct enumerators {
    using type = std::tuple<>;
  };
  template <typename E>
  struct enumerators<E, true> {
    using type = decltype(scan<E>(
        std::make_index_sequence
                < std::is_same_v<std::underlying_type_t<E>, bool>
            ? 2
            : 256 > {}));
  };
  template <typename E>
  using enumerators_t = typename enumerators<E>::type;

  template <typename E>
  inline constexpr std::size_t
      count_v = std::tuple_size_v<enumerators_t<E>>;

  template <typename E, std::size_t I>
  inline constexpr E
      at_v = std::tuple_element_t<I, enumerators_t<E>>::value;

  // One with no enumerator, such as std::byte, is not listed: an
  // empty list would count as covered.
  template <typename E>
  inline constexpr bool is_listed_v = count_v<E> > 0;

  // Whether v (an E or an integer) is an enumerator of E. Integers
  // compare by value, so one that would wrap into E never matches.
  template <typename E, typename T, std::size_t... I>
  constexpr bool contains(const T &v, std::index_sequence<I...>) {
    if constexpr (std::is_same_v<T, E>) {
      return ((v == at_v<E, I>) || ...);
    }
    else {
      auto equals = [&](long long e) {
        return std::is_signed_v<T>
                   ? static_cast<long long>(v) == e
                   : e >= 0
                         && static_cast<unsigned long long>(v)
                                == static_cast<unsigned long long>(
                                    e);
      };
      return (
          equals(static_cast<long long>(
              static_cast<std::underlying_type_t<E>>(at_v<E, I>)))
          || ...);
    }
  }

} // namespace ptn::detail::core::common::detail::enums
