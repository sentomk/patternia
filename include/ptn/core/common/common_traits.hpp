#pragma once

#include <cstdint>
#include <cstdlib>

// Core type traits used by the matching engine.
//
// This header provides fundamental type traits and utilities for
// pattern matching, including case expression detection, handler
// invocability checks, and result type deduction.

#include "ptn/pattern/base/binding_traits.hpp"
#include "ptn/pattern/base/fwd.h"
#include <cstddef>
#include <type_traits>
#include <tuple>
#include <utility>

// Forward declarations.
namespace ptn::detail::core::dsl::detail {
  template <typename Pattern, typename Handler>
  struct case_expr;
}

namespace ptn::detail::pat::detail {
  struct wildcard_t;
  struct binding_pattern;
} // namespace ptn::detail::pat::detail
namespace ptn::detail::pat {
  struct bind_factory;
}
// End of forward declarations.

namespace ptn::detail::core::traits {

  // Basic type extraction.

  // Detects if a type is a `case_expr`.
  template <typename T>
  struct is_case_expr : std::false_type {};

  template <typename Pattern, typename Handler>
  struct is_case_expr<dsl::detail::case_expr<Pattern, Handler>>
      : std::true_type {};

  template <typename T>
  inline constexpr bool is_case_expr_v = is_case_expr<T>::value;

  // Extracts the `Pattern` type from a `case_expr`.
  template <typename Case>
  struct case_pattern {
    using type = void;
  };

  template <typename Pattern, typename Handler>
  struct case_pattern<dsl::detail::case_expr<Pattern, Handler>> {
    using type = Pattern;
  };

  template <typename Case>
  using case_pattern_t = typename case_pattern<
      std::remove_cv_t<Case>>::type;

  // Extracts the `Handler` type from a `case_expr`.
  template <typename Case>
  struct case_handler {
    using type = void;
  };

  template <typename Pattern, typename Handler>
  struct case_handler<dsl::detail::case_expr<Pattern, Handler>> {
    using type = Handler;
  };

  template <typename Case>
  using case_handler_t = typename case_handler<
      std::remove_cv_t<Case>>::type;

  // Fallback Semantics (pattern-level vs match-level)

  enum class fallback_level : std::uint8_t {
    none,
    pattern, // e.g. wildcard '_'
    match    // e.g. otherwise(...)
  };

  // Base: everything is not a fallback by default.
  template <typename T>
  struct fallback_semantics {
    static constexpr fallback_level level = fallback_level::none;
  };

  // Pattern-level fallback: wildcard pattern '_'
  // NOTE: adjust the wildcard type name if your wildcard type lives
  // elsewhere.
  template <>
  struct fallback_semantics<pat::detail::wildcard_t> {
    static constexpr fallback_level level = fallback_level::pattern;
  };

  template <typename T>
  inline constexpr bool
      is_pattern_fallback_v = fallback_semantics<
                                  std::decay_t<T>>::level
                              == fallback_level::pattern;

  template <typename T>
  inline constexpr bool
      is_match_fallback_v = fallback_semantics<
                                std::decay_t<T>>::level
                            == fallback_level::match;

  // Case-level helper: does this case's pattern act as pattern-level
  // fallback?
  template <typename Case>
  inline constexpr bool is_fallback_case_v = is_pattern_fallback_v<
      case_pattern_t<Case>>;

  // Only the bare binding forms `$` and `$()` are unconditional.
  // Keep this separate from fallback_semantics: existing case lists
  // may contain more cases (including `_`) after a binding pattern.
  template <typename T>
  inline constexpr bool
      is_unconditional_binding_v = std::is_same_v<std::decay_t<T>,
                                                  pat::bind_factory>
                                   || std::is_same_v<
                                       std::decay_t<T>,
                                       pat::detail::binding_pattern>;

  // Handler Invocability Check (C++17)

  namespace detail {
    // Whether H accepts the elements of Tuple as arguments. Tested
    // with std::is_invocable rather than through std::apply: apply
    // returns decltype(auto), so naming its result instantiates its
    // body, and a mismatch is a hard error rather than a
    // substitution failure. MSVC's apply is not SFINAE-friendly
    // either.
    template <typename H, typename Tuple>
    struct is_invocable_with_tuple;

    template <typename H, typename... Args>
    struct is_invocable_with_tuple<H, std::tuple<Args...>>
        : std::is_invocable<H, Args...> {};

    // Does the class type T have a call operator? T is probed
    // without instantiating any operator() body: a type deriving
    // from both T and a class with a known operator() has an
    // ambiguous `operator()` exactly when T has one. This also works
    // for generic and overloaded call operators, so a generic lambda
    // whose body only compiles for its real arguments is classified
    // correctly.
    struct probe_call_operator {
      void operator()();
    };

    template <typename T>
    struct probe_derived : T, probe_call_operator {};

    template <typename T, typename = void>
    struct has_call_operator_probe : std::true_type {};

    template <typename T>
    struct has_call_operator_probe<
        T,
        std::void_t<decltype(&probe_derived<T>::operator())>>
        : std::false_type {};

    // A final class cannot be derived from, so for it only a single
    // non-template operator() is recognised.
    template <typename T, typename = void>
    struct has_unique_call_operator : std::false_type {};

    template <typename T>
    struct has_unique_call_operator<
        T,
        std::void_t<decltype(&T::operator())>> : std::true_type {};

    template <typename T, bool IsClass = std::is_class_v<T>>
    struct class_has_call_operator : std::false_type {};

    template <typename T>
    struct class_has_call_operator<T, true>
        : std::conditional_t<std::is_final_v<T>,
                             has_unique_call_operator<T>,
                             has_call_operator_probe<T>> {};

    // Detect if a type is "handler-like".
    template <typename T>
    struct is_handler_like_impl {
    private:
      using D = std::decay_t<T>;

      static constexpr bool
          has_call_operator = class_has_call_operator<D>::value;

      static constexpr bool is_function_type = std::is_function_v<D>;

      // Pointers to members are invoked like functions
      // (`&Circle::area` calls the member on the bound value).
      static constexpr bool
          is_member_pointer = std::is_member_pointer_v<D>;

      static constexpr bool
          is_function_pointer = std::is_pointer_v<D>
                                && std::is_function_v<
                                    std::remove_pointer_t<D>>;

      static constexpr bool
          is_function_reference = std::is_reference_v<T>
                                  && std::is_function_v<
                                      std::remove_reference_t<T>>;

    public:
      static constexpr bool value = has_call_operator
                                    || is_function_type
                                    || is_member_pointer
                                    || is_function_pointer
                                    || is_function_reference;
    };

    template <typename T>
    inline constexpr bool
        is_handler_like_v = is_handler_like_impl<T>::value;

    // "Value-like" is everything that is not "handler-like".
    template <typename T>
    inline constexpr bool is_value_like_v = !is_handler_like_v<T>;

    // Lazily checks narrowed-value invocability only when a pattern
    // binds nothing and the handler is not callable with zero args.
    template <bool ZeroBind,
              bool NullaryInvocable,
              typename Handler,
              typename Pattern,
              typename Subject>
    struct is_narrowed_handler_invocable : std::false_type {};

    template <typename Handler, typename Pattern, typename Subject>
    struct is_narrowed_handler_invocable<true,
                                         false,
                                         Handler,
                                         Pattern,
                                         Subject>
        : std::is_invocable<
              Handler,
              pat::base::narrowed_subject_t<
                  Pattern,
                  const std::remove_reference_t<Subject> &>> {};
  } // namespace detail

  // Checks whether a case's handler is invocable for a given subject
  // type.
  //
  // Resolution:
  // - When the pattern binds values: invoke with the bound values,
  //   or with no arguments if the handler ignores them.
  // - When the pattern binds nothing: invoke with no arguments if
  //   possible; otherwise invoke with the pattern's narrowed value.
  template <typename Case, typename Subject>
  struct is_handler_invocable {
  private:
    using handler_type     = case_handler_t<Case>;
    using pattern_type     = case_pattern_t<Case>;
    using bound_args_tuple = pat::base::binding_args_t<pattern_type,
                                                       Subject>;

    static constexpr bool
        zero_bind = std::tuple_size_v<bound_args_tuple> == 0;
    static constexpr bool
        nullary_ok = std::is_invocable_v<handler_type>;
    static constexpr bool
        bound_ok = !zero_bind
                   && detail::is_invocable_with_tuple<
                       handler_type,
                       bound_args_tuple>::value;
    static constexpr bool narrowed_ok = detail::
        is_narrowed_handler_invocable<zero_bind,
                                      nullary_ok,
                                      handler_type,
                                      pattern_type,
                                      Subject>::value;

  public:
    static constexpr bool value = bound_ok || nullary_ok
                                  || narrowed_ok;
  };

  template <typename Case, typename Subject>
  inline constexpr bool
      is_handler_invocable_v = is_handler_invocable<Case,
                                                    Subject>::value;

  // Case and Match Result Types

  // Computes the result type of a single case expression.
  template <typename Subject, typename Case>
  struct case_result {
  private:
    // Extract handler and pattern types from the case expression.
    using handler_type = case_handler_t<Case>;
    using pattern_type = case_pattern_t<Case>;

    // Get the tuple of bound arguments from pattern matching.
    using bound_args_tuple = pat::base::binding_args_t<pattern_type,
                                                       Subject>;

  public:
    // Keep result deduction type-only. Select lazily so invalid
    // handlers report the same diagnostic before match validation
    // on every compiler, without forming an invalid invoke_result.
    template <bool Invocable, typename H, typename... Args>
    struct invoke_result_or_assert {
      static_assert(Invocable,
                    "[Patternia.match] Handler signature does not "
                    "match the pattern's binding result.");
      using type = void;
    };

    template <typename H, typename... Args>
    struct invoke_result_or_assert<true, H, Args...>
        : std::invoke_result<H, Args...> {};

    template <bool NullaryInvocable, typename H>
    struct zero_bind_result {
      using narrowed_t = pat::base::narrowed_subject_t<
          pattern_type,
          const std::remove_reference_t<Subject> &>;
      using type = typename invoke_result_or_assert<
          std::is_invocable_v<H, narrowed_t>,
          H,
          narrowed_t>::type;
    };

    template <typename H>
    struct zero_bind_result<true, H> : std::invoke_result<H> {};

    template <bool BoundInvocable, typename H, typename... Args>
    struct select_result
        : invoke_result_or_assert<std::is_invocable_v<H>, H> {};

    template <typename H, typename... Args>
    struct select_result<true, H, Args...>
        : std::invoke_result<H, Args...> {};

    template <bool ZeroBind, typename H, typename Tuple>
    struct dispatch_result;

    template <typename H, typename Tuple>
    struct dispatch_result<true, H, Tuple>
        : zero_bind_result<std::is_invocable_v<H>, H> {};

    template <typename H, typename... Args>
    struct dispatch_result<false, H, std::tuple<Args...>>
        : select_result<std::is_invocable_v<H, Args...>,
                        H,
                        Args...> {};

  public:
    // The result type when the handler is invoked.
    using type = typename dispatch_result<
        std::tuple_size_v<bound_args_tuple> == 0,
        handler_type,
        bound_args_tuple>::type;
  };

  template <typename Subject, typename Case>
  using case_result_t = typename case_result<Subject, Case>::type;

  namespace detail {

    // Helper to deduce the result type of an `otherwise` handler.
    // First overload: handler takes subject as parameter.
    template <typename O, typename S>
    static constexpr auto get_otherwise_result_impl(int)
        -> decltype(std::declval<O>()(std::declval<S &>()));

    // Second overload: handler takes no parameters.
    template <typename O, typename S>
    static constexpr auto
    get_otherwise_result_impl(...) -> decltype(std::declval<O>()());

    // A marker type used for "logically unreachable" fallback paths.
    // It participates in std::common_type so that it never pollutes
    // the final match result type computation.
    struct unreachable_t {
      template <typename T>
      [[noreturn]] constexpr operator T() const noexcept {
#if defined(__clang__) || defined(__GNUC__)
        __builtin_trap();
#elif defined(_MSC_VER)
        __debugbreak();
        std::abort();
#else
        std::abort();
#endif
      }
    };

  } // namespace detail

  template <typename Otherwise, typename Subject>
  using otherwise_result_t =
      decltype(detail::get_otherwise_result_impl<Otherwise, Subject>(
          0));

  // Computes the common result type of the entire match expression.
  template <typename Subject, typename Otherwise, typename... Cases>
  struct match_result {

  private:
    // Result type of the otherwise handler.
    using otherwise_result = otherwise_result_t<Otherwise, Subject>;

    // Tuple containing result types of all case expressions.
    using cases_result_tuple = std::tuple<
        case_result_t<Subject, Cases>...>;

    // Helper function to check if all case results are void type.
    template <typename Tuple, std::size_t... Is>
    static constexpr bool
    all_cases_void_impl(std::index_sequence<Is...>) {
      return (std::is_void_v<std::tuple_element_t<Is, Tuple>>
              && ...);
    }

    // Check if all case handlers return void.
    static constexpr bool
        all_cases_void = all_cases_void_impl<cases_result_tuple>(
            std::make_index_sequence<sizeof...(Cases)>{});

    // Check if the otherwise handler returns void.
    static constexpr bool
        otherwise_is_void = std::is_void_v<otherwise_result>;

    // Helper to select result type without instantiating
    // std::common_type_t on void-returning (statement-style)
    // matches.
    template <bool AllVoid, typename Dummy = void>
    struct match_result_impl;

    template <typename Dummy>
    struct match_result_impl<true, Dummy> {
      using type = void;
    };

    template <typename Dummy>
    struct match_result_impl<false, Dummy> {
      using type = std::common_type_t<
          case_result_t<Subject, Cases>...,
          otherwise_result>;
    };

  public:
    // Determine the common result type:
    // - If all handlers return void, the match expression returns
    // void.
    // - Otherwise, use the common type of all handler results.
    using type = typename match_result_impl<
        all_cases_void && otherwise_is_void>::type;
  };

  template <typename Subject, typename Otherwise, typename... Cases>
  using match_result_t = typename match_result<Subject,
                                               Otherwise,
                                               Cases...>::type;

  // Type trait to detect if a type should be treated as void-like.
  //
  // This is used to determine if a type should be considered
  // equivalent to void for the purposes of return type deduction and
  // validation.
  template <typename T>
  struct is_void_like : std::false_type {};

  // Specialization for void type.
  template <>
  struct is_void_like<void> : std::true_type {};

  // Specialization for function types returning void.
  template <typename... Args>
  struct is_void_like<void(Args...)> : std::true_type {};

  // Helper variable template for is_void_like trait.
  template <typename T>
  inline constexpr bool is_void_like_v = is_void_like<T>::value;

} // namespace ptn::detail::core::traits

// Specialize std::common_type for unreachable_t.
// This is allowed because unreachable_t is a user-defined type.
namespace std {

  template <>
  struct common_type<
      ptn::detail::core::traits::detail::unreachable_t,
      ptn::detail::core::traits::detail::unreachable_t> {
    using type = ptn::detail::core::traits::detail::unreachable_t;
  };

  template <typename T>
  struct common_type<
      T,
      ptn::detail::core::traits::detail::unreachable_t> {
    using type = T;
  };

  template <typename T>
  struct common_type<
      ptn::detail::core::traits::detail::unreachable_t,
      T> {
    using type = T;
  };

} // namespace std
