#pragma once

// Compile-time exhaustiveness checking for a case list.
//
// A match without a trailing `_` or `$` compiles when its cases
// cover every value of the subject. Coverage is checked for:
//
//   - std::variant<Ts...>: every alternative has a case that matches
//     all of its values (is<T>, alt<I>, with or without $(...), with
//     a subpattern that matches every value, or through any(...));
//   - bool: eq<true> and eq<false>;
//   - nullable subjects: none and some with a total subpattern.
//
// Any subject is covered by a last case that matches every value,
// such as `_` or `$`. A case with a guard, and a pattern whose
// result is only known at run time (eq<>(x), guards, plain values),
// never counts as coverage. When a checkable match is incomplete,
// the uncovered alternatives or values appear as template arguments
// of missing_case in the diagnostic.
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

#include "ptn/core/common/enum_values.hpp"
#include "ptn/core/common/owned_eval.hpp"

// Only diagnostics name these types; users never write them, so they
// live in ptn::detail with the rest of the implementation.
namespace ptn::detail::exhaustiveness {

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
    static_assert(
        sizeof...(Missing) == 0,
        "[Patternia.on]: non-exhaustive match. The template "
        "arguments of missing_case name the alternatives or "
        "values that no case covers. Tip: add a case for "
        "each, or end the list with '_ >> handler'.");
  };

  // Instantiated with the position of a case, counted from 1, that
  // can never be selected: the cases before it already match every
  // value it matches.
  template <std::size_t Position>
  struct redundant_case {
    static_assert(
        Position == 0,
        "[Patternia.on]: redundant case. The template "
        "argument of redundant_case is its position, counted "
        "from 1: the cases before it already match every "
        "value it matches, so it can never be selected. Tip: "
        "delete it, or move it before the cases that cover "
        "it.");
  };

} // namespace ptn::detail::exhaustiveness

namespace ptn::detail::core::common::detail::coverage {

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

  // tup(...) on a subject of its size, every element subpattern
  // total.
  template <typename S, typename Seq, typename... Ps>
  struct tuple_elements_total;
  template <typename S, std::size_t... I, typename... Ps>
  struct tuple_elements_total<S, std::index_sequence<I...>, Ps...>
      : std::bool_constant<(
            is_total_v<Ps,
                       decltype(pat::detail::tuple_get<I>(
                           std::declval<const S &>()))>
            && ...)> {};

  template <typename... Ps, typename S>
  struct is_total<
      pat::detail::tuple_pattern<Ps...>,
      S,
      std::enable_if_t<
          pat::detail::has_tuple_size<S, sizeof...(Ps)>::value>>
      : tuple_elements_total<S,
                             std::index_sequence_for<Ps...>,
                             Ps...> {};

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

  // --- Two-state subjects: bool values and nullable presence.
  // ---------------------------

  template <typename P, typename S, bool B, typename = void>
  struct covers_state : std::bool_constant<is_total_v<P, S>> {};

  template <typename P, typename S, bool B>
  inline constexpr bool
      covers_state_v = covers_state<canonical_t<P>, S, B>::value;

  // Only a literal of type bool covers a bool value. Its value is
  // read only then: a literal of another type that compares with
  // bool may not convert to it.
  template <auto V, bool B>
  struct bool_literal_is : std::bool_constant<V == B> {};

  template <auto V, bool B>
  struct covers_state<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      bool,
      B> : std::conjunction<std::is_same<decltype(V), bool>,
                            bool_literal_is<V, B>> {};

  template <typename S>
  struct covers_state<pat::detail::none_pattern, S, false>
      : pat::detail::is_nullable<S> {};

  template <typename Sub, typename S>
  struct covers_state<
      pat::detail::some_pattern<Sub>,
      S,
      true,
      std::enable_if_t<pat::detail::is_nullable<S>::value>>
      : std::bool_constant<
            is_total_v<Sub, decltype(*std::declval<S &>())>> {};

  template <typename Tag, typename Sub, typename S, bool B>
  struct covers_state<pat::detail::binding_as_pattern<Tag, Sub>,
                      S,
                      B>
      : std::bool_constant<covers_state_v<Sub, S, B>> {};

  template <typename... Ps, typename S, bool B>
  struct covers_state<pat::detail::any_pattern<Ps...>, S, B>
      : std::bool_constant<(covers_state_v<Ps, S, B> || ...)> {};

  template <typename... Ps, typename S, bool B>
  struct covers_state<pat::detail::all_pattern<Ps...>, S, B>
      : std::bool_constant<(covers_state_v<Ps, S, B> && ...)> {};

  // --- Listed enumerations (enum_values.hpp): state I is the I-th
  // distinct enumerator value.

  template <auto V, typename E, std::size_t I>
  struct literal_is_enumerator
      : std::bool_constant<V == enums::at_v<E, I>> {};

  template <typename P, typename E, std::size_t I>
  struct covers_enum : std::bool_constant<is_total_v<P, E>> {};
  template <typename P, typename E, std::size_t I>
  inline constexpr bool
      covers_enum_v = covers_enum<canonical_t<P>, E, I>::value;
  template <auto V, typename E, std::size_t I>
  struct covers_enum<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      E,
      I> : std::conjunction<std::is_same<decltype(V), E>,
                            literal_is_enumerator<V, E, I>> {};
  template <typename Tag, typename Sub, typename E, std::size_t I>
  struct covers_enum<pat::detail::binding_as_pattern<Tag, Sub>, E, I>
      : std::bool_constant<covers_enum_v<Sub, E, I>> {};
  template <typename... Ps, typename E, std::size_t I>
  struct covers_enum<pat::detail::any_pattern<Ps...>, E, I>
      : std::bool_constant<(covers_enum_v<Ps, E, I> || ...)> {};
  template <typename... Ps, typename E, std::size_t I>
  struct covers_enum<pat::detail::all_pattern<Ps...>, E, I>
      : std::bool_constant<(covers_enum_v<Ps, E, I> && ...)> {};

  template <typename E, std::size_t I, typename... Ps>
  struct enumerator_covered
      : std::bool_constant<(covers_enum_v<Ps, E, I> || ...)> {};

  template <typename E, typename Seq, typename... Ps>
  struct every_enumerator_covered;
  template <typename E, std::size_t... I, typename... Ps>
  struct every_enumerator_covered<E,
                                  std::index_sequence<I...>,
                                  Ps...>
      : std::conjunction<enumerator_covered<E, I, Ps...>...> {};

  // --- Whole case lists.
  // --------------------------------------------

  template <typename S>
  inline constexpr bool
      is_checkable_v = is_variant<S>::value
                       || std::is_same_v<S, bool>
                       || pat::detail::is_nullable<S>::value
                       || enums::is_listed_v<S>;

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

  template <typename S, bool B, typename... Ps>
  struct state_covered
      : std::bool_constant<(covers_state_v<Ps, S, B> || ...)> {};

  template <typename S, typename Seq, typename... Ps>
  struct every_alt_covered;
  template <typename S, std::size_t... I, typename... Ps>
  struct every_alt_covered<S, std::index_sequence<I...>, Ps...>
      : std::bool_constant<(alt_covered<S, I, Ps...>::value
                            && ...)> {};

  template <typename S, typename... Ps>
  struct covers_every_value
      : std::conditional_t<
            enums::is_listed_v<S>,
            every_enumerator_covered<
                S,
                std::make_index_sequence<enums::count_v<S>>,
                Ps...>,
            std::conjunction<
                std::bool_constant<
                    std::is_same_v<S, bool>
                    || pat::detail::is_nullable<S>::value>,
                state_covered<S, false, Ps...>,
                state_covered<S, true, Ps...>>> {};
  template <typename... Ts, typename... Ps>
  struct covers_every_value<std::variant<Ts...>, Ps...>
      : every_alt_covered<std::variant<Ts...>,
                          std::index_sequence_for<Ts...>,
                          Ps...> {};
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

  template <typename S, typename List, typename = void>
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

  // The uncovered enumerators, as value<E::x>.
  template <typename E, typename... Ps>
  struct missing<E,
                 pattern_list<E, Ps...>,
                 std::enable_if_t<enums::is_listed_v<E>>> {
    template <std::size_t I>
    using entry = std::conditional_t<
        enumerator_covered<E, I, Ps...>::value,
        std::tuple<>,
        std::tuple<exhaustiveness::value<enums::at_v<E, I>>>>;

    template <std::size_t... I>
    static auto entries(std::index_sequence<I...>)
        -> decltype(std::tuple_cat(std::declval<entry<I>>()...));

    using type = typename as_missing_case<decltype(entries(
        std::make_index_sequence<enums::count_v<E>>{}))>::type;
  };

  template <typename S, typename... Ps>
  struct missing<S,
                 pattern_list<S, Ps...>,
                 std::enable_if_t<!enums::is_listed_v<S>
                                  && !is_variant<S>::value>> {
    template <bool Present>
    using state = std::conditional_t<
        std::is_same_v<S, bool>,
        exhaustiveness::value<Present>,
        std::conditional_t<Present,
                           pat::detail::some_factory,
                           pat::detail::none_pattern>>;

    template <bool B>
    using entry = std::conditional_t<
        state_covered<S, B, Ps...>::value,
        std::tuple<>,
        std::tuple<state<B>>>;

    using type = typename as_missing_case<decltype(std::tuple_cat(
        std::declval<entry<false>>(),
        std::declval<entry<true>>()))>::type;
  };

  // --- Redundant cases: every state a case can match (alternative
  // I, or false/empty = 0 and true/present = 1) is covered earlier.
  // Unknown patterns can match every state, and a guard narrows what
  // a case covers, not what it can match.

  template <typename S, typename = void>
  struct state_count : std::integral_constant<std::size_t, 2> {};
  template <typename... Ts>
  struct state_count<std::variant<Ts...>>
      : std::integral_constant<std::size_t, sizeof...(Ts)> {};
  template <typename E>
  struct state_count<E, std::enable_if_t<enums::is_listed_v<E>>>
      : std::integral_constant<std::size_t, enums::count_v<E>> {};

  template <typename P, typename S, std::size_t I, typename = void>
  struct may_match : std::true_type {};
  template <typename P, typename S, std::size_t I>
  inline constexpr bool
      may_match_v = may_match<canonical_t<P>, S, I>::value;

  template <typename T, typename Sub, typename... Ts, std::size_t I>
  struct may_match<pat::detail::type_is_pattern<T, Sub>,
                   std::variant<Ts...>,
                   I>
      : std::is_same<
            meta::remove_cvref_t<T>,
            std::variant_alternative_t<I, std::variant<Ts...>>> {};
  template <std::size_t J,
            typename Sub,
            typename... Ts,
            std::size_t I>
  struct may_match<pat::detail::type_alt_pattern<J, Sub>,
                   std::variant<Ts...>,
                   I> : std::bool_constant<J == I> {};
  // A literal of another type than bool may compare with either
  // value.
  template <auto V, std::size_t I>
  struct may_match<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      bool,
      I>
      : std::disjunction<
            std::negation<std::is_same<decltype(V), bool>>,
            bool_literal_is<V, I == 1>> {};
  template <typename S, std::size_t I>
  struct may_match<
      pat::detail::none_pattern,
      S,
      I,
      std::enable_if_t<pat::detail::is_nullable<S>::value>>
      : std::bool_constant<I == 0> {};
  template <typename Sub, typename S, std::size_t I>
  struct may_match<
      pat::detail::some_pattern<Sub>,
      S,
      I,
      std::enable_if_t<pat::detail::is_nullable<S>::value>>
      : std::bool_constant<I == 1> {};
  template <typename Tag, typename Sub, typename S, std::size_t I>
  struct may_match<pat::detail::binding_as_pattern<Tag, Sub>, S, I>
      : std::bool_constant<may_match_v<Sub, S, I>> {};
  template <typename Inner, typename Pred, typename S, std::size_t I>
  struct may_match<pat::mod::guarded_pattern<Inner, Pred>, S, I>
      : std::bool_constant<may_match_v<Inner, S, I>> {};
  template <typename... Ps, typename S, std::size_t I>
  struct may_match<pat::detail::any_pattern<Ps...>, S, I>
      : std::bool_constant<(may_match_v<Ps, S, I> || ...)> {};
  template <typename... Ps, typename S, std::size_t I>
  struct may_match<pat::detail::all_pattern<Ps...>, S, I>
      : std::bool_constant<(may_match_v<Ps, S, I> && ...)> {};

  template <typename P, typename S, std::size_t I, typename = void>
  struct covers : std::bool_constant<covers_state_v<P, S, I == 1>> {
  };
  template <typename P, typename E, std::size_t I>
  struct covers<P, E, I, std::enable_if_t<enums::is_listed_v<E>>>
      : std::bool_constant<covers_enum_v<P, E, I>> {};
  // A literal of the enumeration can match only its own state.
  template <auto V, typename E, std::size_t I>
  struct may_match<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      E,
      I,
      std::enable_if_t<enums::is_listed_v<E>>>
      : std::disjunction<std::negation<std::is_same<decltype(V), E>>,
                         literal_is_enumerator<V, E, I>> {};
  template <typename P, typename... Ts, std::size_t I>
  struct covers<P, std::variant<Ts...>, I>
      : std::bool_constant<covers_alt_v<P, std::variant<Ts...>, I>> {
  };

  // Case K cannot be selected in state I.
  template <typename S,
            typename Ps,
            std::size_t K,
            std::size_t I,
            typename Earlier = std::make_index_sequence<K>>
  struct unreachable_in;
  template <typename S,
            typename Ps,
            std::size_t K,
            std::size_t I,
            std::size_t... J>
  struct unreachable_in<S, Ps, K, I, std::index_sequence<J...>>
      : std::bool_constant<
            !may_match_v<std::tuple_element_t<K, Ps>, S, I>
            || (covers<std::tuple_element_t<J, Ps>, S, I>::value
                || ...)> {};

  template <typename S,
            typename Ps,
            std::size_t K,
            typename States = std::make_index_sequence<
                state_count<S>::value>>
  struct redundant_at;
  // A case that can match no state (is<T> with a foreign T) reports
  // its own error instead.
  template <typename S, typename Ps, std::size_t K, std::size_t... I>
  struct redundant_at<S, Ps, K, std::index_sequence<I...>>
      : std::conjunction<
            std::bool_constant<(
                may_match_v<std::tuple_element_t<K, Ps>, S, I>
                || ...)>,
            unreachable_in<S, Ps, K, I>...> {};

  // Position, counted from 1, of the first redundant case, or 0. A
  // last case that matches every value stays allowed.
  template <typename S,
            typename Ps,
            std::size_t K     = 0,
            bool        AtEnd = (K == std::tuple_size_v<Ps>)>
  struct first_redundant
      : std::conditional_t<
            std::conjunction<std::negation<std::conjunction<
                                 std::bool_constant<
                                     K + 1 == std::tuple_size_v<Ps>>,
                                 std::bool_constant<is_total_v<
                                     std::tuple_element_t<K, Ps>,
                                     S>>>>,
                             redundant_at<S, Ps, K>>::value,
            std::integral_constant<std::size_t, K + 1>,
            first_redundant<S, Ps, K + 1>> {};
  template <typename S, typename Ps, std::size_t K>
  struct first_redundant<S, Ps, K, true>
      : std::integral_constant<std::size_t, 0> {};

  template <typename S, typename... Cases>
  using redundant_case_position = first_redundant<
      S,
      std::tuple<traits::case_pattern_t<Cases>...>>;

} // namespace ptn::detail::core::common::detail::coverage
