#pragma once

#include <cassert>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/pattern/type.hpp"
#include "ptn/pattern/wildcard.hpp"

namespace ptn::detail::pat::detail {

  template <typename S>
  struct is_optional : std::false_type {};
  template <typename T>
  struct is_optional<std::optional<T>> : std::true_type {};

  template <typename S>
  struct is_nullable : is_optional<S> {};
  template <typename T>
  struct is_nullable<T *> : std::is_object<T> {};
  template <typename T, typename D>
  struct is_nullable<std::unique_ptr<T, D>>
      : std::bool_constant<std::is_object_v<T>
                           && !std::is_array_v<T>> {};
  template <typename T>
  struct is_nullable<std::shared_ptr<T>>
      : std::bool_constant<std::is_object_v<T>
                           && !std::is_array_v<T>> {};

  template <typename S>
  constexpr void require_nullable() {
    static_assert(
        is_nullable<S>::value,
        "[Patternia.some/none]: expected std::optional or a "
        "dereferenceable object pointer.");
  }

  template <typename S>
  constexpr bool has_value(const S &subject) noexcept {
    require_nullable<S>();
    return static_cast<bool>(subject);
  }

  // An owned optional can hand its value to the selected handler.
  // Moving a pointer into match never transfers its pointee.
  template <typename S>
  constexpr decltype(auto) nullable_value(S &&subject) {
    if constexpr (is_optional<meta::remove_cvref_t<S>>::value) {
      assert(subject.has_value());
      return *std::forward<S>(subject);
    }
    else if constexpr (is_nullable<meta::remove_cvref_t<S>>::value)
      return std::as_const(*subject);
    else {
      require_nullable<meta::remove_cvref_t<S>>();
      // Keep handler deduction well-formed so MSVC reports the
      // subject diagnostic instead of discarding the overload.
      return std::as_const(subject);
    }
  }

  template <typename Sub>
  struct some_pattern
      : base::pattern_base<some_pattern<Sub>>,
        std::conditional_t<
            traits::is_binding_pattern_v<Sub>,
            base::binding_pattern_base<some_pattern<Sub>>,
            non_binding_base> {
    Sub subpattern;

    constexpr explicit some_pattern(Sub sub)
        : subpattern(std::move(sub)) {
    }

    template <typename S>
    constexpr bool match(const S &subject) const {
      return detail::has_value(subject)
             && subpattern.match(detail::nullable_value(subject));
    }

    template <typename S>
    constexpr decltype(auto) bind(const S &subject) const {
      return subpattern.bind(detail::nullable_value(subject));
    }
  };

  struct some_factory : some_pattern<wildcard_t> {
    constexpr some_factory()
        : some_pattern<wildcard_t>(wildcard_t{}) {
    }

    template <typename P>
    constexpr auto operator()(P &&p) const {
      return some_pattern<base::as_pattern_t<P>>(
          base::as_pattern(std::forward<P>(p)));
    }
  };

  struct none_pattern : base::pattern_base<none_pattern> {
    template <typename S>
    constexpr bool match(const S &subject) const noexcept {
      return !detail::has_value(subject);
    }

    template <typename S>
    constexpr auto bind(const S &) const noexcept {
      return std::tuple<>{};
    }
  };
} // namespace ptn::detail::pat::detail

namespace ptn::detail::pat {
  inline constexpr detail::some_factory some{};
  inline constexpr detail::none_pattern none{};
} // namespace ptn::detail::pat

namespace ptn::detail::pat::base {
  template <>
  struct canonical_pattern<pat::detail::some_factory> {
    using type = pat::detail::some_pattern<pat::detail::wildcard_t>;
  };

  template <typename Sub, typename S>
  struct default_binding_args<pat::detail::some_pattern<Sub>, S>
      : binding_args<Sub,
                     meta::remove_cvref_t<
                         decltype(pat::detail::nullable_value(
                             std::declval<const S &>()))>> {};

  template <typename Sub, typename S>
  struct default_narrowed_subject<pat::detail::some_pattern<Sub>,
                                  S> {
    using inner = narrowed_subject<
        Sub,
        decltype(pat::detail::nullable_value(std::declval<S>()))>;
    using type = typename inner::type;
    static constexpr decltype(auto) get(S subject) {
      return inner::get(
          pat::detail::nullable_value(static_cast<S>(subject)));
    }
  };
  template <typename S>
  struct default_narrowed_subject<pat::detail::some_factory, S>
      : narrowed_subject<
            canonical_pattern_t<pat::detail::some_factory>,
            S> {};

  template <typename Sub>
  struct guard_resolver<pat::detail::some_pattern<Sub>>
      : guard_resolver<Sub> {};
} // namespace ptn::detail::pat::base
