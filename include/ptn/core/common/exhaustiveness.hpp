#pragma once

// Compile-time exhaustiveness checking for a case list.
//
// A match without a trailing `_` or `$` compiles when its cases
// cover every value of the subject. This first version proves
// coverage for two subjects:
//
//   - std::variant<Ts...>: every alternative has a case that matches
//     all of its values (is<T>, alt<I>, with or without $(...), with
//     a subpattern that matches every value, or through any(...));
//   - bool: val<true> and val<false>.
//
// Any subject is covered by a last case that matches every value,
// such as `_` or `$`. A case with a guard, and a pattern whose
// result is only known at run time (lit, pred, plain values), never
// counts as coverage. When a checkable match is incomplete, the
// uncovered alternatives or values appear as template arguments of
// ptn::exhaustiveness::missing_case in the diagnostic.
//
// Everything here is computed on types, with no function bodies: the
// analysis runs only at compile time, and MSVC does not accept class
// type constants read back during constant evaluation of a
// template's static members.

#include <cstddef>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "ptn/core/common/owned_eval.hpp"

namespace ptn::exhaustiveness {

  // Names an uncovered alternative of a variant subject: its index
  // and type. The index tells apart alternatives of the same type.
  template <std::size_t Index, typename T>
  struct alternative {};

  // Names an uncovered value of a subject such as bool.
  template <auto Value>
  struct value {};

  // Instantiated with the uncovered alternatives or values of an
  // incomplete match, so that the compiler prints them.
  template <typename... Missing>
  struct missing_case {
    static_assert(sizeof...(Missing) == 0,
                  "[Patternia.on]: non-exhaustive match. The "
                  "template arguments "
                  "of ptn::exhaustiveness::missing_case name the "
                  "alternatives or "
                  "values that no case covers. Tip: add a case for "
                  "each, or end "
                  "the list with '_ >> handler'.");
  };

} // namespace ptn::exhaustiveness

namespace ptn::core::common::detail::coverage {

  template <typename T>
  struct is_variant : std::false_type {};
  template <typename... Ts>
  struct is_variant<std::variant<Ts...>> : std::true_type {};

  template <typename P>
  using canonical_t = pat::base::canonical_pattern_t<P>;

  // --- Total patterns: match every value of S.
  // ----------------------

  template <typename P, typename S, typename = void>
  struct is_total : std::false_type {};

  template <typename P, typename S>
  inline constexpr bool
      is_total_v = is_total<canonical_t<P>,
                            meta::remove_cvref_t<S>>::value;

  template <typename S>
  struct is_total<pat::detail::wildcard_t, S> : std::true_type {};
  template <typename S>
  struct is_total<pat::bind_factory, S> : std::true_type {};
  template <typename S>
  struct is_total<pat::detail::binding_pattern, S> : std::true_type {
  };

  // has<...> without subpatterns only requires the members to exist.
  template <auto... Ms, typename S>
  struct is_total<pat::detail::has_pattern<Ms...>, S>
      : std::true_type {};
  template <typename H, typename S>
  struct is_total<pat::detail::structural_bind_pattern<H>, S>
      : std::true_type {};

  template <typename... Ps, auto... Ms, typename S>
  struct is_total<
      pat::detail::has_sub_pattern<std::tuple<Ps...>, Ms...>,
      S,
      std::enable_if_t<(has_member_access<S, Ms>::value && ...)>>
      : std::bool_constant<(
            is_total_v<Ps, decltype(std::declval<const S &>().*Ms)>
            && ...)> {};

  template <typename Tag, typename Sub, typename S>
  struct is_total<pat::detail::binding_as_pattern<Tag, Sub>, S>
      : std::bool_constant<is_total_v<Sub, S>> {};

  template <typename... Ps, typename S>
  struct is_total<pat::detail::any_pattern<Ps...>, S>
      : std::bool_constant<(is_total_v<Ps, S> || ...)> {};

  template <typename... Ps, typename S>
  struct is_total<pat::detail::all_pattern<Ps...>, S>
      : std::bool_constant<(is_total_v<Ps, S> && ...)> {};

  // --- Variant alternative I covered by a pattern.
  // ------------------

  // T names exactly one alternative of V; otherwise is<T> reports
  // its own diagnostic and covers nothing here.
  template <typename T, typename V>
  struct names_one_alternative;
  template <typename T, typename... Ts>
  struct names_one_alternative<T, std::variant<Ts...>>
      : std::bool_constant<
            ((std::is_same_v<T, Ts> ? 1 : 0) + ... + 0) == 1> {};

  // The subpattern of is<T> / alt<I>, if any, matches every value of
  // alternative I.
  template <typename Sub, typename V, std::size_t I>
  struct subpattern_total
      : std::bool_constant<
            is_total_v<Sub, std::variant_alternative_t<I, V>>> {};
  template <typename V, std::size_t I>
  struct subpattern_total<pat::detail::no_subpattern, V, I>
      : std::true_type {};

  template <typename P, typename V, std::size_t I>
  struct covers_alt : std::bool_constant<is_total_v<P, V>> {};

  template <typename P, typename V, std::size_t I>
  inline constexpr bool
      covers_alt_v = covers_alt<canonical_t<P>, V, I>::value;

  template <typename T, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::type_is_pattern<T, Sub>, V, I>
      : std::conjunction<
            std::is_same<meta::remove_cvref_t<T>,
                         std::variant_alternative_t<I, V>>,
            names_one_alternative<meta::remove_cvref_t<T>, V>,
            subpattern_total<Sub, V, I>> {};

  template <std::size_t J, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::type_alt_pattern<J, Sub>, V, I>
      : std::conjunction<std::bool_constant<J == I>,
                         subpattern_total<Sub, V, I>> {};

  template <typename Tag, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::binding_as_pattern<Tag, Sub>, V, I>
      : std::bool_constant<covers_alt_v<Sub, V, I>> {};

  template <typename... Ps, typename V, std::size_t I>
  struct covers_alt<pat::detail::any_pattern<Ps...>, V, I>
      : std::bool_constant<(covers_alt_v<Ps, V, I> || ...)> {};

  template <typename... Ps, typename V, std::size_t I>
  struct covers_alt<pat::detail::all_pattern<Ps...>, V, I>
      : std::bool_constant<(covers_alt_v<Ps, V, I> && ...)> {};

  // --- bool value B covered by a pattern.
  // ---------------------------

  template <typename P, bool B>
  struct covers_bool : std::bool_constant<is_total_v<P, bool>> {};

  template <typename P, bool B>
  inline constexpr bool
      covers_bool_v = covers_bool<canonical_t<P>, B>::value;

  // Only a literal of type bool covers a bool value. Its value is
  // read only then: a literal of another type that compares with
  // bool may not convert to it.
  template <auto V, bool B>
  struct bool_literal_is : std::bool_constant<V == B> {};

  template <auto V, bool B>
  struct covers_bool<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      B> : std::conjunction<std::is_same<decltype(V), bool>,
                            bool_literal_is<V, B>> {};

  template <typename Tag, typename Sub, bool B>
  struct covers_bool<pat::detail::binding_as_pattern<Tag, Sub>, B>
      : std::bool_constant<covers_bool_v<Sub, B>> {};

  template <typename... Ps, bool B>
  struct covers_bool<pat::detail::any_pattern<Ps...>, B>
      : std::bool_constant<(covers_bool_v<Ps, B> || ...)> {};

  template <typename... Ps, bool B>
  struct covers_bool<pat::detail::all_pattern<Ps...>, B>
      : std::bool_constant<(covers_bool_v<Ps, B> && ...)> {};

  // --- Whole case lists.
  // --------------------------------------------

  template <typename S>
  inline constexpr bool is_checkable_v = is_variant<S>::value
                                         || std::is_same_v<S, bool>;

  // Some pattern at the given positions is total.
  template <typename S, typename Patterns, typename Seq>
  struct any_total_among;
  template <typename S, typename... Ps, std::size_t... I>
  struct any_total_among<S,
                         std::tuple<Ps...>,
                         std::index_sequence<I...>>
      : std::bool_constant<(
            is_total_v<std::tuple_element_t<I, std::tuple<Ps...>>, S>
            || ...)> {};

  template <typename S, std::size_t I, typename... Ps>
  struct alt_covered
      : std::bool_constant<(covers_alt_v<Ps, S, I> || ...)> {};

  template <bool B, typename... Ps>
  struct bool_covered
      : std::bool_constant<(covers_bool_v<Ps, B> || ...)> {};

  template <typename S, typename Seq, typename... Ps>
  struct every_alt_covered;
  template <typename S, std::size_t... I, typename... Ps>
  struct every_alt_covered<S, std::index_sequence<I...>, Ps...>
      : std::bool_constant<(alt_covered<S, I, Ps...>::value
                            && ...)> {};

  template <typename S, typename... Ps>
  struct covers_every_value : std::false_type {};
  template <typename... Ts, typename... Ps>
  struct covers_every_value<std::variant<Ts...>, Ps...>
      : every_alt_covered<std::variant<Ts...>,
                          std::index_sequence_for<Ts...>,
                          Ps...> {};
  template <typename... Ps>
  struct covers_every_value<bool, Ps...>
      : std::bool_constant<bool_covered<false, Ps...>::value
                           && bool_covered<true, Ps...>::value> {};

  template <typename S, typename... Ps>
  struct pattern_list {
    static constexpr std::size_t count    = sizeof...(Ps);
    static constexpr std::size_t but_last = count > 0 ? count - 1
                                                      : 0;

    // A case that matches every value completes the list only as the
    // last case: anything after it could never be selected, and
    // reporting that is a separate check.
    static constexpr bool last_total = any_total_among<
        S,
        std::tuple<Ps...>,
        std::conditional_t<(count > 0),
                           std::index_sequence<but_last>,
                           std::index_sequence<>>>::value;
    static constexpr bool early_total = any_total_among<
        S,
        std::tuple<Ps...>,
        std::make_index_sequence<but_last>>::value;

    // Only a list whose order rules allow it is analysed.
    static constexpr bool analysable = !early_total;

    // conjunction / disjunction instantiate an operand only when the
    // ones before it leave the result open.
    static constexpr bool complete = std::conjunction<
        std::bool_constant<analysable>,
        std::disjunction<std::bool_constant<last_total>,
                         covers_every_value<S, Ps...>>>::value;
  };

  template <typename S, typename... Cases>
  using case_list = pattern_list<S,
                                 traits::case_pattern_t<Cases>...>;

  // The list's analysis, for use as a lazy operand of disjunction: a
  // list that already ends with a fallback is never analysed, so the
  // analysis cannot break a match that compiled without it.
  template <typename List>
  struct list_complete : std::bool_constant<List::complete> {};

  // The uncovered alternatives or values, as missing_case<...>.
  template <typename Tuple>
  struct as_missing_case;
  template <typename... Ms>
  struct as_missing_case<std::tuple<Ms...>> {
    using type = exhaustiveness::missing_case<Ms...>;
  };

  template <typename S, typename List>
  struct missing;

  template <typename... Ts, typename... Ps>
  struct missing<std::variant<Ts...>,
                 pattern_list<std::variant<Ts...>, Ps...>> {
    using V = std::variant<Ts...>;

    template <std::size_t I>
    using entry = std::conditional_t<
        alt_covered<V, I, Ps...>::value,
        std::tuple<>,
        std::tuple<exhaustiveness::alternative<
            I,
            std::variant_alternative_t<I, V>>>>;

    template <std::size_t... I>
    static auto entries(std::index_sequence<I...>)
        -> decltype(std::tuple_cat(std::declval<entry<I>>()...));

    using type = typename as_missing_case<decltype(entries(
        std::index_sequence_for<Ts...>{}))>::type;
  };

  template <typename... Ps>
  struct missing<bool, pattern_list<bool, Ps...>> {
    template <bool B>
    using entry = std::conditional_t<
        bool_covered<B, Ps...>::value,
        std::tuple<>,
        std::tuple<exhaustiveness::value<B>>>;

    using type = typename as_missing_case<decltype(std::tuple_cat(
        std::declval<entry<false>>(),
        std::declval<entry<true>>()))>::type;
  };

} // namespace ptn::core::common::detail::coverage
