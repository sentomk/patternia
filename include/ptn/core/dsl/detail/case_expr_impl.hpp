#pragma once

#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/core/common/diagnostics.hpp"
#include "ptn/core/common/inline.hpp"

// Internal implementation of case expressions.
//
// This header contains the internal case expression structure that
// represents pattern-handler pairs created by the >> operator. This
// is an implementation detail and should not be used directly.

namespace ptn::detail::core::dsl::detail {

  // Result type marker of an `on(...)` pack whose result type is
  // deduced from its handlers.
  struct deduced_result {};

  template <typename Result, typename... Cases>
  struct on_cases;

  // Internal representation of a pattern-handler pair (case).
  //
  // This struct is created implicitly when using the >> operator:
  // ```cpp
  // pattern >> handler  // Creates a case_expr internally.
  // ```
  //
  // Pattern is the pattern type to match against.
  // Handler is the handler type to execute on match.
  //
  // Internal implementation detail. Prefer using the >> operator.
  template <typename Pattern, typename Handler>
  struct case_expr {
    using pattern_type = Pattern;
    using handler_type = Handler;

#if defined(__cpp_no_unique_address)                                \
    && __cpp_no_unique_address >= 201803L
    [[no_unique_address]] Pattern
        pattern; // The pattern to match against.
    [[no_unique_address]] Handler
        handler; // The handler to execute if matched.
#else
    Pattern pattern; // The pattern to match against.
    Handler handler; // The handler to execute if matched.
#endif
  };

  template <typename T>
  struct value_handler {
    T value;

    // Always inlined: a literal match is only lowered to a table
    // when every handler call has been inlined early, see
    // case_pack below.
    template <typename... Args,
              typename Value        = T,
              std::enable_if_t<std::is_copy_constructible_v<Value>,
                               int> = 0>
    PTN_DETAIL_ALWAYS_INLINE constexpr T
    operator()(Args &&...) const & {
      return value;
    }

    template <typename... Args>
    PTN_DETAIL_ALWAYS_INLINE constexpr T operator()(Args &&...) && {
      return std::move(value);
    }
  };

  template <typename Handler>
  struct is_value_handler : std::false_type {};

  template <typename T>
  struct is_value_handler<value_handler<T>> : std::true_type {};

  template <typename Handler>
  inline constexpr bool is_value_handler_v = is_value_handler<
      std::remove_cv_t<std::remove_reference_t<Handler>>>::value;

  template <typename T>
  struct is_on : std::false_type {};

  template <typename Result, typename... Cases>
  struct is_on<on_cases<Result, Cases...>> : std::true_type {};

  template <typename T>
  inline constexpr bool is_on_v = is_on<
      std::remove_cv_t<std::remove_reference_t<T>>>::value;

  // Storage for the cases of an `on(...)` pack.
  //
  // A tuple-like type whose element access is always inlined. GCC
  // turns a literal or variant match into a jump or lookup table
  // only if, by the time its early switch passes run, every access
  // to the case pack has been inlined and the cases are known
  // constants. `std::get` on a `std::tuple` goes through several
  // standard-library helpers that are inlined early or late
  // depending on the order in which the translation unit defines
  // functions, so the same match compiled to a table in one file
  // and to a chain of compares in another.
  //
  // Each case lives in its own base so that `case_get` reaches it
  // with a single static cast. `std::tuple_size` and
  // `std::tuple_element` are specialized below, so type-level code
  // treats a case_pack like a std::tuple.
  template <std::size_t I, typename Case>
  struct case_slot {
    Case value;
  };

  template <typename Indices, typename... Cases>
  struct case_pack_base;

  template <std::size_t... I, typename... Cases>
  struct case_pack_base<std::index_sequence<I...>, Cases...>
      : case_slot<I, Cases>... {
    constexpr case_pack_base() = default;

    template <typename... Exprs>
    constexpr explicit case_pack_base(Exprs &&...exprs)
        : case_slot<I, Cases>{std::forward<Exprs>(exprs)}... {
    }
  };

  template <typename... Cases>
  struct case_pack
      : case_pack_base<std::index_sequence_for<Cases...>, Cases...> {
    using case_pack_base<std::index_sequence_for<Cases...>,
                         Cases...>::case_pack_base;
  };

  // The I-th case of a case_pack, with the pack's value category.
  // The slot type is deduced from the pack's base class.
  template <std::size_t I, typename Case>
  PTN_DETAIL_ALWAYS_INLINE constexpr Case &
  case_get(case_slot<I, Case> &slot) noexcept {
    return slot.value;
  }

  template <std::size_t I, typename Case>
  PTN_DETAIL_ALWAYS_INLINE constexpr const Case &
  case_get(const case_slot<I, Case> &slot) noexcept {
    return slot.value;
  }

  template <std::size_t I, typename Case>
  PTN_DETAIL_ALWAYS_INLINE constexpr Case &&
  case_get(case_slot<I, Case> &&slot) noexcept {
    return static_cast<Case &&>(slot.value);
  }

  template <std::size_t I, typename Case>
  PTN_DETAIL_ALWAYS_INLINE constexpr const Case &&
  case_get(const case_slot<I, Case> &&slot) noexcept {
    return static_cast<const Case &&>(slot.value);
  }

  // Internal callers and tests may also hand the evaluator a plain
  // std::tuple of cases.
  template <std::size_t I, typename... Cases>
  PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
  case_get(std::tuple<Cases...> &cases) noexcept {
    return std::get<I>(cases);
  }

  template <std::size_t I, typename... Cases>
  PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
  case_get(const std::tuple<Cases...> &cases) noexcept {
    return std::get<I>(cases);
  }

  template <std::size_t I, typename... Cases>
  PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
  case_get(std::tuple<Cases...> &&cases) noexcept {
    return std::get<I>(std::move(cases));
  }

  template <std::size_t I, typename... Cases>
  PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
  case_get(const std::tuple<Cases...> &&cases) noexcept {
    return std::get<I>(std::move(cases));
  }

  // Compact case pack used by `match(x) | on(...)`.
  //
  // `Result` is the result type given to `on<Result>(...)`, or
  // `deduced_result` for `on(...)`, whose result type is the common
  // type of its handlers' results.
  template <typename Result, typename... Cases>
  struct on_cases {
    using result_spec = Result;
    using tuple_type  = case_pack<Cases...>;

    tuple_type cases;

    template <typename... Exprs,
              typename = std::enable_if_t<sizeof...(Exprs)
                                          == sizeof...(Cases)>>
    constexpr explicit on_cases(Exprs &&...exprs)
        : cases(std::forward<Exprs>(exprs)...) {
      (core::common::static_assert_case_expression<Cases>(), ...);
    }
  };

  // `on(cases...)`: the match result is the common type of the
  // handlers' results, or `void` when every handler returns `void`.
  template <typename... Exprs>
  constexpr auto on(Exprs &&...exprs) {
    return on_cases<deduced_result, std::decay_t<Exprs>...>(
        std::forward<Exprs>(exprs)...);
  }

  // The domain of on<E>(...): the enumerators of E.
  template <typename E>
  struct enum_domain {};

  // The domain of on<within<L, H>>(...): the integers in [L, H).
  template <auto L, auto H>
  struct within {};

  template <typename D>
  struct is_within : std::false_type {};
  template <auto L, auto H>
  struct is_within<within<L, H>> : std::true_type {};

  // `on<E>(cases...)`: the subject (an E or an integer) must be an
  // enumerator of E, and the cases match it as an E.
  // `on<within<L, H>>(cases...)`: the subject, an integer, must be
  // in [L, H), and the cases match it as it is. An explicit template
  // argument selects this overload, not the one above.
  template <typename Domain, typename... Exprs>
  constexpr auto on(Exprs &&...exprs) {
    static_assert(
        std::is_enum_v<Domain> || is_within<Domain>::value,
        "[Patternia.on]: on<D>(...) takes an enumeration D or "
        "ptn::within<L, H>, the domain of the subject's values; "
        "on<R> no longer sets the result type. For that, write "
        "ptn::match<R>(subject) | on(...), as for "
        "std::visit<R>.");
    // Otherwise the cases still form a valid match: no other error.
    using spec = std::conditional_t<
        std::is_enum_v<Domain>,
        enum_domain<Domain>,
        std::conditional_t<is_within<Domain>::value,
                           Domain,
                           deduced_result>>;
    return on_cases<spec, std::decay_t<Exprs>...>(
        std::forward<Exprs>(exprs)...);
  }

} // namespace ptn::detail::core::dsl::detail

namespace std {

  template <typename... Cases>
  struct tuple_size<
      ptn::detail::core::dsl::detail::case_pack<Cases...>>
      : integral_constant<size_t, sizeof...(Cases)> {};

  template <size_t I, typename... Cases>
  struct tuple_element<
      I,
      ptn::detail::core::dsl::detail::case_pack<Cases...>>
      : tuple_element<I, tuple<Cases...>> {};

} // namespace std
