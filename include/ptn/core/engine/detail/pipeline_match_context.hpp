#pragma once

// Implementation of the pipeline-only match context.
//
// This header contains the internal object returned by
// `match(subject)`. It borrows lvalue subjects and owns rvalue
// subjects until evaluation through `std::move(context) | on(...)`.

#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/core/common/common_traits.hpp"
#include "ptn/core/common/diagnostics.hpp"
#include "ptn/core/common/inline.hpp"
#include "ptn/core/common/owned_eval.hpp"
#include "ptn/core/common/exhaustiveness.hpp"
#include "ptn/core/dsl/detail/case_expr_impl.hpp"
#include "ptn/core/engine/detail/match_impl.hpp"

namespace ptn::detail::core::engine::detail {

  // Checks for `match<R>(x)`: a handler result `From` must convert
  // to `R`. A reference `R` must bind to the handler's own result,
  // not to a temporary converted from it, which would dangle once
  // the match returns. Type-only, so nothing here runs at compile
  // time but the traits themselves.
  template <typename From, typename To>
  struct is_explicit_result_reference_convertible
      : std::bool_constant<std::is_reference_v<From>
                           && std::is_convertible_v<From, To>
                           && std::is_convertible_v<
                               std::remove_reference_t<From> *,
                               std::remove_reference_t<To> *>> {};

  template <typename From, typename To>
  struct is_explicit_result_convertible
      : std::conditional_t<
            std::is_void_v<To>,
            std::true_type,
            std::conditional_t<
                std::is_reference_v<To>,
                is_explicit_result_reference_convertible<From, To>,
                std::is_convertible<From, To>>> {};

  template <typename From, typename To>
  inline constexpr bool is_explicit_result_convertible_v =
      is_explicit_result_convertible<From, To>::value;

  // One assertion per case, so the compiler names the case index of
  // a handler whose result does not fit.
  template <typename Result, std::size_t CaseIndex, typename From>
  constexpr void static_assert_explicit_result() {
    static_assert(
        is_explicit_result_convertible_v<From, Result>,
        "[Patternia.match]: a handler's result does not convert to "
        "the result type given to match<R>(...). Every handler is "
        "checked, including handlers of cases that are never "
        "selected. A reference R must bind directly to a reference "
        "the handler returns.");
  }

  template <typename Result, typename... From, std::size_t... I>
  constexpr void
  static_assert_explicit_results(std::index_sequence<I...>) {
    (static_assert_explicit_result<Result, I, From>(), ...);
  }

  template <typename Result, typename Tuple>
  struct explicit_results_check;

  template <typename Result, typename... From>
  struct explicit_results_check<Result, std::tuple<From...>> {
    static constexpr bool
        value = (is_explicit_result_convertible_v<From, Result>
                 && ...);

    static constexpr void assert_each() {
      static_assert_explicit_results<Result, From...>(
          std::index_sequence_for<From...>{});
    }
  };

  template <typename Result>
  inline constexpr bool is_deduced_result_v = std::
      is_same_v<Result, core::dsl::detail::deduced_result>;

  template <typename Result>
  inline constexpr bool is_explicit_result_type_valid_v =
      !std::is_array_v<Result> && !std::is_function_v<Result>
      && !std::is_abstract_v<std::remove_cv_t<Result>>;

  template <typename Result>
  constexpr void static_assert_explicit_result_type() {
    static_assert(
        !std::is_array_v<Result> && !std::is_function_v<Result>,
        "[Patternia.match]: match<R>(...) needs R to be void, an "
        "object type or a reference; a function cannot "
        "return an array or a function type.");
    static_assert(
        !std::is_abstract_v<std::remove_cv_t<Result>>,
        "[Patternia.match]: match<R>(...) cannot return an "
        "abstract class by value. Use a reference or a "
        "pointer as R.");
  }

  // Whether a case's result is unreachable_t, which a handler yields
  // after reporting its own diagnostic, such as a `case | f` whose
  // callable cannot take the handler's result. Such a match is not
  // evaluated for its result: converting unreachable_t to a class
  // result is ambiguous on MSVC, which would report that instead of
  // the handler's own diagnostic.
  template <typename Results>
  struct has_unreachable_result;

  template <typename... Rs>
  struct has_unreachable_result<std::tuple<Rs...>>
      : std::bool_constant<(
            std::is_same_v<
                std::remove_cv_t<std::remove_reference_t<Rs>>,
                traits::detail::unreachable_t>
            || ...)> {};

  template <typename S, typename Cases, std::size_t... I>
  auto owned_case_results(std::index_sequence<I...>)
      -> std::tuple<core::common::detail::owned_case_result_t<
          decltype(core::dsl::detail::case_get<I>(
              std::declval<Cases>())),
          S>...>;

  // A message on [[nodiscard]] is C++20; clang flags it under
  // -pedantic in C++17, so older modes get the plain attribute.
  // MatchResult is the type ptn::match<R>(x) asks for, or
  // deduced_result.
  template <typename TV,
            typename MatchResult = core::dsl::detail::deduced_result>
  class
#if __cplusplus >= 202002L                                          \
    || (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L)
      [[nodiscard("[Patternia.match]: incomplete match expression. "
                  "Use `match(subject) | on(...)`.")]]
#else
      [[nodiscard]]
#endif
      pipeline_match_context {

  public:
    using subject_type = TV;
    static_assert(
        core::common::is_subject_type_valid_v<subject_type>,
        "[Patternia.match]: context must borrow an lvalue or "
        "own a subject object.");

  private:
    subject_type subject_;

    // Domain is void, or the interval_domain of on<within<L, H>>,
    // which the coverage checks use in place of the subject's type.
    template <typename Result,
              typename Domain,
              typename... Cases,
              typename CasesStorage>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    eval_on_cases(CasesStorage &&pipeline_cases) && {
      if constexpr ((traits::is_case_expr_v<Cases> && ...)) {
        return std::move(*this)
            .template eval_valid_on_cases<Result, Domain, Cases...>(
                std::forward<CasesStorage>(pipeline_cases));
      }
      else {
        // Stop before handler deduction and dispatch planning can
        // produce unrelated errors for a malformed case pack.
        (core::common::static_assert_case_expression<Cases>(), ...);
        return traits::detail::unreachable_t{};
      }
    }

    template <typename Result,
              typename Domain,
              typename... Cases,
              typename CasesStorage>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    eval_valid_on_cases(CasesStorage &&pipeline_cases) && {
      using coverage_subject = typename core::common::detail::
          coverage::coverage_subject<
              Domain,
              meta::remove_cvref_t<subject_type>,
              Cases...>::type;
      core::common::static_assert_no_unreachable_alt_after_plain_alt<
          Cases...>();

      constexpr bool no_unreachable_cases =
          !core::common::has_unreachable_case_v<Cases...>;
      static_assert(no_unreachable_cases,
                    "[Patternia.on]: case sequence contains "
                    "unreachable cases. "
                    "Tip: ensure wildcard '_' is last and remove "
                    "shadowed cases.");

      // Cases that earlier ones cover, for subjects with known
      // states.
      if constexpr (no_unreachable_cases
                    && !core::common::detail::
                           has_unreachable_alt_after_plain_alt<
                               Cases...>::value
                    && core::common::detail::coverage::
                        is_checkable_v<coverage_subject>) {
        constexpr std::size_t redundant = core::common::detail::
            coverage::redundant_case_position<coverage_subject,
                                              Cases...>::value;
        if constexpr (redundant != 0) {
          static_cast<void>(
              sizeof(exhaustiveness::redundant_case<redundant>));
        }
      }

      constexpr bool has_pattern_fallback_in_on =
          (traits::is_pattern_fallback_v<
               traits::case_pattern_t<Cases>>
           || ...);
      constexpr bool ends_with_binding_fallback = [] {
        if constexpr (sizeof...(Cases) == 0) {
          return false;
        }
        else {
          using last_case = std::tuple_element_t<
              sizeof...(Cases) - 1,
              std::tuple<Cases...>>;
          return traits::is_unconditional_binding_v<
              traits::case_pattern_t<last_case>>;
        }
      }();
      using decayed_subject = coverage_subject;
      using coverage_t      = core::common::detail::coverage::
          case_list<decayed_subject, Cases...>;
      // A list with a fallback is complete without being analysed.
      constexpr bool complete = std::disjunction<
          std::bool_constant<has_pattern_fallback_in_on
                             || ends_with_binding_fallback>,
          core::common::detail::coverage::list_complete<
              coverage_t>>::value;

      if constexpr (!complete) {
        constexpr bool
            checkable = core::common::detail::coverage::
                            is_checkable_v<decayed_subject>
                        && coverage_t::analysable;
        static_assert(checkable,
                      "[Patternia.on]: missing fallback. "
                      "Tip: add '_ >> handler' or '$ >> handler' "
                      "as the last case (without a guard).");
        if constexpr (checkable) {
          // Names the uncovered alternatives or values.
          static_cast<void>(sizeof(
              typename core::common::detail::coverage::
                  missing<decayed_subject, coverage_t>::type));
        }
        return traits::detail::unreachable_t{};
      }
      else if constexpr (!is_deduced_result_v<Result>) {
        return std::move(*this)
            .template eval_explicit_result_cases<Result, Cases...>(
                std::forward<CasesStorage>(pipeline_cases));
      }
      else if constexpr (!std::is_lvalue_reference_v<subject_type>) {
        // owned_case_result_t validates each handler against the
        // actual owned bindings and the case pack's value category.
        using result_info = decltype(core::common::detail::
                                         owned_result_type<
                                             subject_type,
                                             CasesStorage &&>(
                                             std::index_sequence_for<
                                                 Cases...>{}));
        static_assert(
            result_info::valid,
            "[Patternia.match]: handlers must all return void or "
            "values with a common result type.");
        using results_t = decltype(owned_case_results<
                                   subject_type,
                                   CasesStorage &&>(
            std::index_sequence_for<Cases...>{}));
        if constexpr (has_unreachable_result<results_t>::value) {
          return std::move(*this).report_unreachable_cases(
              std::forward<CasesStorage>(pipeline_cases));
        }
        else if constexpr (result_info::valid) {
          return core::common::detail::eval_owned_cases<
              typename result_info::type>(
              subject_, std::forward<CasesStorage>(pipeline_cases));
        }
      }
      else {
        (core::common::static_assert_valid_case<Cases,
                                                subject_type>(),
         ...);
        if constexpr (!(traits::is_handler_invocable_v<Cases,
                                                       subject_type>
                        && ...)) {
          // Stop before computing a result type from a handler that
          // cannot be called: the diagnostic above is the useful
          // one.
          return traits::detail::unreachable_t{};
        }
        else if constexpr (has_unreachable_result<std::tuple<
                               traits::case_result_t<subject_type,
                                                     Cases>...>>::
                               value) {
          return std::move(*this).report_unreachable_cases(
              std::forward<CasesStorage>(pipeline_cases));
        }
        else {
          auto dummy_fallback =
              [](auto &&...) -> core::traits::detail::unreachable_t {
            return {};
          };
          using dummy_handler_t = decltype(dummy_fallback);

          core::common::static_assert_valid_match<subject_type,
                                                  dummy_handler_t,
                                                  Cases...>();

          using result_type = core::traits::match_result_t<
              subject_type,
              dummy_handler_t,
              Cases...>;

          if constexpr (traits::is_void_like_v<result_type>) {
            match_impl::eval<result_type>(
                std::forward<subject_type>(subject_),
                std::forward<CasesStorage>(pipeline_cases),
                std::move(dummy_fallback));
          }
          else {
            return match_impl::eval<result_type>(
                std::forward<subject_type>(subject_),
                std::forward<CasesStorage>(pipeline_cases),
                std::move(dummy_fallback));
          }
        }
      }
    }

    // Instantiates the handlers, so that each reports its own
    // diagnostic, without converting any result: the cases are
    // evaluated as `match<void>` would. Reached only when a case's
    // result is unreachable_t, so the program does not compile and
    // this never runs.
    template <typename CasesStorage>
    constexpr traits::detail::unreachable_t
    report_unreachable_cases(CasesStorage &&pipeline_cases) && {
      if constexpr (!std::is_lvalue_reference_v<subject_type>) {
        core::common::detail::eval_owned_cases<void>(
            subject_, std::forward<CasesStorage>(pipeline_cases));
      }
      else {
        auto dummy_fallback =
            [](auto &&...) -> core::traits::detail::unreachable_t {
          return {};
        };
        match_impl::eval<void>(
            std::forward<subject_type>(subject_),
            std::forward<CasesStorage>(pipeline_cases),
            std::move(dummy_fallback));
      }
      return {};
    }

    // `match<Result>(x)`: the handlers' results need no common type;
    // each one must convert to `Result`.
    template <typename Result,
              typename... Cases,
              typename CasesStorage>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    eval_explicit_result_cases(CasesStorage &&pipeline_cases) && {
      static_assert_explicit_result_type<Result>();

      if constexpr (!is_explicit_result_type_valid_v<Result>) {
        // Stop before checking handler results against an invalid R.
        return traits::detail::unreachable_t{};
      }
      else if constexpr (!std::is_lvalue_reference_v<subject_type>) {
        // owned_case_result_t validates each handler against the
        // actual owned bindings and the case pack's value category.
        using results_t = decltype(owned_case_results<
                                   subject_type,
                                   CasesStorage &&>(
            std::index_sequence_for<Cases...>{}));
        using check_t   = explicit_results_check<Result, results_t>;
        check_t::assert_each();
        if constexpr (!check_t::value) {
          return traits::detail::unreachable_t{};
        }
        else if constexpr (has_unreachable_result<
                               results_t>::value) {
          return std::move(*this).report_unreachable_cases(
              std::forward<CasesStorage>(pipeline_cases));
        }
        else {
          return core::common::detail::eval_owned_cases<Result>(
              subject_, std::forward<CasesStorage>(pipeline_cases));
        }
      }
      else {
        (core::common::static_assert_valid_case<Cases,
                                                subject_type>(),
         ...);
        if constexpr ((traits::is_handler_invocable_v<Cases,
                                                      subject_type>
                       && ...)) {
          using results_t = std::tuple<
              traits::case_result_t<subject_type, Cases>...>;
          using check_t = explicit_results_check<Result, results_t>;
          check_t::assert_each();
          if constexpr (!check_t::value) {
            return traits::detail::unreachable_t{};
          }
          else if constexpr (has_unreachable_result<
                                 results_t>::value) {
            return std::move(*this).report_unreachable_cases(
                std::forward<CasesStorage>(pipeline_cases));
          }
          else {
            auto dummy_fallback = [](auto &&...)
                -> core::traits::detail::unreachable_t {
              return {};
            };
            return match_impl::eval<Result>(
                std::forward<subject_type>(subject_),
                std::forward<CasesStorage>(pipeline_cases),
                std::move(dummy_fallback));
          }
        }
        else {
          return traits::detail::unreachable_t{};
        }
      }
    }

    template <typename, typename>
    friend class pipeline_match_context;

    template <typename Spec>
    struct enum_domain_of {
      using type = void;
    };
    template <typename E>
    struct enum_domain_of<core::dsl::detail::enum_domain<E>> {
      using type = E;
    };

    template <typename Spec>
    struct within_of;
    template <auto L, auto H>
    struct within_of<core::dsl::detail::within<L, H>> {
      static constexpr auto lo = L;
      static constexpr auto hi = H;
    };

    // Helper for `on<E>(...)`: taking `Enum` as a template parameter
    // avoids an MSVC C++17 bug where a function-local dependent type
    // alias `E` fails to resolve inside `static_cast<E>(subject_)`.
    template <typename Enum,
              typename... Cases,
              typename CasesStorage>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    eval_enum_domain(CasesStorage &&cases) && {
      namespace en      = core::common::detail::enums;
      using S           = meta::remove_cvref_t<subject_type>;
      constexpr bool by = std::is_same_v<S, Enum>
                          || std::is_integral_v<S>;
      static_assert(
          en::is_listed_v<Enum>,
          "[Patternia.on]: on<E> needs the enumerators of E: "
          "an enumeration with a one-byte underlying type.");
      static_assert(
          by,
          "[Patternia.on]: on<E> takes a subject of type E "
          "or of an integer type.");
      if constexpr (en::is_listed_v<Enum> && by) {
        core::common::detail::require_domain(en::contains<Enum>(
            std::as_const(subject_),
            std::make_index_sequence<en::count_v<Enum>>{}));
        auto narrowed = static_cast<Enum>(subject_);
        return pipeline_match_context<Enum, MatchResult>::create(
                   std::move(narrowed))
            .template eval_on_cases<MatchResult, void, Cases...>(
                std::forward<CasesStorage>(cases));
      }
      else {
        return traits::detail::unreachable_t{};
      }
    }

    // `on<E>(...)`: the subject must be an enumerator of E, then the
    // cases match it as an owned E. `on<within<L, H>>(...)`: the
    // subject must be an integer in [L, H), then the cases match it.
    template <typename Spec,
              typename... Cases,
              typename CasesStorage>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    apply_on(CasesStorage &&cases) && {
      using E = typename enum_domain_of<Spec>::type;
      if constexpr (core::dsl::detail::is_within<Spec>::value) {
        using S           = meta::remove_cvref_t<subject_type>;
        constexpr auto L  = within_of<Spec>::lo;
        constexpr auto H  = within_of<Spec>::hi;
        constexpr bool ok = pat::detail::interval_check<L, H>::valid;
        constexpr bool by = pat::detail::is_integer_v<S>;
        static_assert(by,
                      "[Patternia.on]: on<within<L, H>> takes an "
                      "integer subject.");
        if constexpr (ok && by) {
          core::common::detail::require_domain(
              pat::detail::in_interval<L, H>(
                  std::as_const(subject_)));
          return std::move(*this)
              .template eval_on_cases<
                  MatchResult,
                  core::common::detail::coverage::
                      interval_domain<S, L, H>,
                  Cases...>(std::forward<CasesStorage>(cases));
        }
        else {
          return traits::detail::unreachable_t{};
        }
      }
      else if constexpr (std::is_void_v<E>) {
        return std::move(*this)
            .template eval_on_cases<MatchResult, void, Cases...>(
                std::forward<CasesStorage>(cases));
      }
      else {
        return std::move(*this)
            .template eval_enum_domain<
                typename enum_domain_of<Spec>::type,
                Cases...>(std::forward<CasesStorage>(cases));
      }
    }

  public:
    static constexpr auto create(subject_type &&subject) {
      return pipeline_match_context{
          std::forward<subject_type>(subject)};
    }

    explicit constexpr pipeline_match_context(subject_type &&subject)
        : subject_(std::forward<subject_type>(subject)) {
    }

    template <typename Spec, typename... Cases>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto) operator|(
        core::dsl::detail::on_cases<Spec, Cases...> &on_cases) && {
      return std::move(*this).template apply_on<Spec, Cases...>(
          on_cases.cases);
    }

    template <typename Spec, typename... Cases>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto)
    operator|(const core::dsl::detail::on_cases<Spec, Cases...>
                  &on_cases) && {
      return std::move(*this).template apply_on<Spec, Cases...>(
          on_cases.cases);
    }

    template <typename Spec, typename... Cases>
    PTN_DETAIL_ALWAYS_INLINE constexpr decltype(auto) operator|(
        core::dsl::detail::on_cases<Spec, Cases...> &&on_cases) && {
      return std::move(*this).template apply_on<Spec, Cases...>(
          std::move(on_cases.cases));
    }
  };

} // namespace ptn::detail::core::engine::detail
