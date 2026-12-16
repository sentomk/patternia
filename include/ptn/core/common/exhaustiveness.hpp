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
//   - nullable subjects: none and some with a total subpattern;
//   - tuple-like subjects, such as those of match(a, b): every
//     combination of their elements' states (one for other types).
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

#include <algorithm>
#include <cstddef>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "ptn/core/common/enum_values.hpp"
#include "ptn/core/common/owned_eval.hpp"
#include "ptn/pattern/range.hpp"

// Only diagnostics name these types; users never write them, so they
// live in ptn::detail with the rest of the implementation.
namespace ptn::detail::exhaustiveness {

  // Names an uncovered alternative of a variant subject: its index
  // and type. The index tells apart alternatives of the same type.
  // When only some values of the alternative are uncovered, State
  // names them.
  template <std::size_t Index, typename T, typename... State>
  struct alternative {};

  // Names the uncovered integers [Lo, Hi) of a within<L, H> domain.
  template <auto Lo, auto Hi>
  struct range {};

  // Names uncovered present values of an optional or pointer
  // subject.
  template <typename State>
  struct some {};

  // Names an uncovered value of a subject such as bool.
  template <auto Value>
  struct value {};

  // Names an uncovered combination of a tuple-like subject's values.
  template <typename... Elements>
  struct tup {};

  // An element of such a combination whose type is not checked.
  struct any_value {};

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

  // Defined below.
  template <typename P, typename S, std::size_t I, typename = void>
  struct covers;
  template <typename S, typename = void>
  struct nested_states;

  // --- Variant alternative A, inner state K, covered by a pattern.
  // ------------------

  // T names exactly one alternative of V; otherwise is<T> reports
  // its own diagnostic and covers nothing here.
  template <typename T, typename V>
  struct names_one_alternative;
  template <typename T, typename... Ts>
  struct names_one_alternative<T, std::variant<Ts...>>
      : std::bool_constant<
            ((std::is_same_v<T, Ts> ? 1 : 0) + ... + 0) == 1> {};

  // The subpattern of is<T> / alt<I> / some(...), if any, covers the
  // value of S in state I (see nested_states): every value of its
  // type when S's states are not split by the value's states.
  template <typename Sub, typename S, std::size_t I>
  struct subpattern_covers
      : std::conditional_t<
            nested_states<S>::split,
            covers<Sub,
                   typename nested_states<S>::template value_t<I>,
                   nested_states<S>::template inner<I>>,
            std::bool_constant<is_total_v<
                Sub,
                typename nested_states<S>::template value_t<I>>>> {};
  template <typename S, std::size_t I>
  struct subpattern_covers<pat::detail::no_subpattern, S, I>
      : std::true_type {};

  template <typename P, typename V, std::size_t I>
  struct covers_alt : std::bool_constant<is_total_v<P, V>> {};

  template <typename P, typename V, std::size_t I>
  inline constexpr bool
      covers_alt_v = covers_alt<canonical_t<P>, V, I>::value;

  template <typename T, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::type_is_pattern<T, Sub>, V, I>
      : std::conjunction<
            std::is_same<
                meta::remove_cvref_t<T>,
                typename nested_states<V>::template value_t<I>>,
            names_one_alternative<meta::remove_cvref_t<T>, V>,
            subpattern_covers<Sub, V, I>> {};

  template <std::size_t J, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::type_alt_pattern<J, Sub>, V, I>
      : std::conjunction<
            std::bool_constant<
                J == nested_states<V>::template outer<I>>,
            subpattern_covers<Sub, V, I>> {};

  template <typename Tag, typename Sub, typename V, std::size_t I>
  struct covers_alt<pat::detail::binding_as_pattern<Tag, Sub>, V, I>
      : std::bool_constant<covers_alt_v<Sub, V, I>> {};

  template <typename... Ps, typename V, std::size_t I>
  struct covers_alt<pat::detail::any_pattern<Ps...>, V, I>
      : std::bool_constant<(covers_alt_v<Ps, V, I> || ...)> {};

  template <typename... Ps, typename V, std::size_t I>
  struct covers_alt<pat::detail::all_pattern<Ps...>, V, I>
      : std::bool_constant<(covers_alt_v<Ps, V, I> && ...)> {};

  // --- bool values.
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

  // --- Whole case lists.
  // --------------------------------------------

  // Defined below.
  template <typename S>
  struct is_interval_states;
  template <typename S, typename = void>
  struct tuple_states;
  template <typename S, typename... Ps>
  struct every_state_covered;

  template <typename S>
  inline constexpr bool
      is_checkable_v = is_variant<S>::value
                       || std::is_same_v<S, bool>
                       || pat::detail::is_nullable<S>::value
                       || enums::is_listed_v<S>
                       || tuple_states<S>::checkable
                       || is_interval_states<S>::value;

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
                         every_state_covered<S, Ps...>>>::value;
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

  // --- Redundant cases: every state a case can match (alternative
  // I, or false/empty = 0 and true/present = 1) is covered earlier.
  // Unknown patterns can match every state, and a guard narrows what
  // a case covers, not what it can match.

  template <typename S, typename = void>
  struct state_count : std::integral_constant<std::size_t, 2> {};
  template <typename... Ts>
  struct state_count<std::variant<Ts...>>
      : std::integral_constant<
            std::size_t,
            nested_states<std::variant<Ts...>>::count> {};
  template <typename S>
  struct state_count<
      S,
      std::enable_if_t<pat::detail::is_nullable<S>::value>>
      : std::integral_constant<std::size_t,
                               nested_states<S>::count> {};
  template <typename E>
  struct state_count<E, std::enable_if_t<enums::is_listed_v<E>>>
      : std::integral_constant<std::size_t, enums::count_v<E>> {};

  template <typename P, typename S, std::size_t I, typename = void>
  struct may_match : std::true_type {};
  template <typename P, typename S, std::size_t I>
  inline constexpr bool
      may_match_v = may_match<canonical_t<P>, S, I>::value;

  // The subpattern of is<T> / alt<I> / some(...), if any, may match
  // the value of S in state I.
  template <typename Sub, typename S, std::size_t I>
  struct subpattern_may_match
      : std::disjunction<
            std::bool_constant<!nested_states<S>::split>,
            may_match<canonical_t<Sub>,
                      typename nested_states<S>::template value_t<I>,
                      nested_states<S>::template inner<I>>> {};
  template <typename S, std::size_t I>
  struct subpattern_may_match<pat::detail::no_subpattern, S, I>
      : std::true_type {};

  template <typename T, typename Sub, typename... Ts, std::size_t I>
  struct may_match<pat::detail::type_is_pattern<T, Sub>,
                   std::variant<Ts...>,
                   I>
      : std::conjunction<
            std::is_same<meta::remove_cvref_t<T>,
                         typename nested_states<std::variant<
                             Ts...>>::template value_t<I>>,
            subpattern_may_match<Sub, std::variant<Ts...>, I>> {};
  template <std::size_t J,
            typename Sub,
            typename... Ts,
            std::size_t I>
  struct may_match<pat::detail::type_alt_pattern<J, Sub>,
                   std::variant<Ts...>,
                   I>
      : std::conjunction<
            std::bool_constant<J
                               == nested_states<std::variant<
                                   Ts...>>::template outer<I>>,
            subpattern_may_match<Sub, std::variant<Ts...>, I>> {};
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
      : std::conjunction<std::bool_constant<I != 0>,
                         subpattern_may_match<Sub, S, I>> {};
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

  template <typename P, typename S, std::size_t I, typename>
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

  // --- Whole lists: every state of S is covered by some case. The
  // uncovered states, as missing_case<...>.

  // State I of S, as named in missing_case.
  // An element of a tuple-like subject that is not checked.
  template <typename S, std::size_t I, typename = void>
  struct state_name {
    using type = exhaustiveness::any_value;
  };
  template <typename... Ts, std::size_t I>
  struct state_name<std::variant<Ts...>, I> {
    using type = typename nested_states<
        std::variant<Ts...>>::template name<I>;
  };
  template <std::size_t I>
  struct state_name<bool, I> {
    using type = exhaustiveness::value<I == 1>;
  };
  template <typename E, std::size_t I>
  struct state_name<E, I, std::enable_if_t<enums::is_listed_v<E>>> {
    using type = exhaustiveness::value<enums::at_v<E, I>>;
  };
  template <typename S, std::size_t I>
  struct state_name<
      S,
      I,
      std::enable_if_t<pat::detail::is_nullable<S>::value>> {
    using type = typename nested_states<S>::template name<I>;
  };

  template <typename S, std::size_t I, typename... Ps>
  struct state_covered_by
      : std::bool_constant<(covers<Ps, S, I>::value || ...)> {};

  template <typename S, typename Seq, typename... Ps>
  struct all_states_covered;
  template <typename S, std::size_t... I, typename... Ps>
  struct all_states_covered<S, std::index_sequence<I...>, Ps...>
      : std::conjunction<state_covered_by<S, I, Ps...>...> {};
  template <typename S, typename... Ps>
  struct every_state_covered
      : all_states_covered<
            S,
            std::make_index_sequence<state_count<S>::value>,
            Ps...> {};

  template <typename S, typename... Ps>
  struct missing<S, pattern_list<S, Ps...>> {
    template <std::size_t I>
    using entry = std::conditional_t<
        state_covered_by<S, I, Ps...>::value,
        std::tuple<>,
        std::tuple<typename state_name<S, I>::type>>;

    template <std::size_t... I>
    static auto entries(std::index_sequence<I...>)
        -> decltype(std::tuple_cat(std::declval<entry<I>>()...));

    using type = typename as_missing_case<decltype(entries(
        std::make_index_sequence<state_count<S>::value>{}))>::type;
  };

  // --- Tuple-like subjects: one state per combination of the
  // elements' states, the first element's most significant. An
  // unchecked element has one state, which only a total pattern
  // covers. Over max_states combinations, nothing is checked.

  inline constexpr std::size_t max_states = 64;

  template <typename S, std::size_t J>
  using element_t = meta::remove_cvref_t<std::tuple_element_t<J, S>>;

  template <typename E>
  inline constexpr std::size_t
      states_of = is_checkable_v<E> ? state_count<E>::value : 1;

  template <typename S, std::size_t I>
  struct state_name<S,
                    I,
                    std::enable_if_t<tuple_states<S>::checkable>> {
    using type = typename tuple_states<S>::template name<I>;
  };

  // Product of Ns..., at most max_states + 1.
  template <std::size_t... Ns>
  struct states_product : std::integral_constant<std::size_t, 1> {};
  template <std::size_t N, std::size_t... Ns>
  struct states_product<N, Ns...>
      : std::integral_constant<
            std::size_t,
            (N * states_product<Ns...>::value > max_states
                 ? max_states + 1
                 : N * states_product<Ns...>::value)> {};

  template <typename S, typename Seq>
  struct tuple_states_of;
  template <typename S, std::size_t... J>
  struct tuple_states_of<S, std::index_sequence<J...>> {
    static constexpr std::size_t
        count = states_product<states_of<element_t<S, J>>...>::value;
    static constexpr bool
        checkable = (is_checkable_v<element_t<S, J>> || ...)
                    && count <= max_states;

    // The state of element K in state I.
    template <std::size_t I, std::size_t K>
    static constexpr std::size_t
        digit = I
                / states_product<(J > K ? states_of<element_t<S, J>>
                                        : 1)...>::value
                % states_of<element_t<S, K>>;

    using elements = std::tuple<element_t<S, J>...>;
    template <std::size_t I>
    using digits = std::index_sequence<digit<I, J>...>;

    template <std::size_t I>
    using name = exhaustiveness::tup<
        typename state_name<element_t<S, J>, digit<I, J>>::type...>;
  };

  template <typename S, typename>
  struct tuple_states {
    static constexpr bool checkable = false;
  };
  template <typename S>
  struct tuple_states<
      S,
      std::enable_if_t<pat::detail::is_tuple_like<S>::value
                       && std::tuple_size<S>::value - 1 < 16>>
      : tuple_states_of<
            S,
            std::make_index_sequence<std::tuple_size<S>::value>> {};

  template <typename S>
  struct state_count<S, std::enable_if_t<tuple_states<S>::checkable>>
      : std::integral_constant<std::size_t, tuple_states<S>::count> {
  };

  // tup(...) covers state I when each element pattern covers its
  // part.
  template <typename Es, typename Digits, typename... Ps>
  struct elements_cover;
  template <typename... Es, std::size_t... D, typename... Ps>
  struct elements_cover<std::tuple<Es...>,
                        std::index_sequence<D...>,
                        Ps...>
      : std::conjunction<covers<Ps, Es, D>...> {};

  template <typename P, typename S, std::size_t I, typename = void>
  struct tuple_covers : std::bool_constant<is_total_v<P, S>> {};
  template <typename... Ps, typename S, std::size_t I>
  struct tuple_covers<
      pat::detail::tuple_pattern<Ps...>,
      S,
      I,
      std::enable_if_t<
          pat::detail::has_tuple_size<S, sizeof...(Ps)>::value>>
      : elements_cover<typename tuple_states<S>::elements,
                       typename tuple_states<S>::template digits<I>,
                       Ps...> {};
  template <typename... Ps, typename S, std::size_t I>
  struct tuple_covers<pat::detail::any_pattern<Ps...>, S, I>
      : std::bool_constant<(
            tuple_covers<canonical_t<Ps>, S, I>::value || ...)> {};
  template <typename... Ps, typename S, std::size_t I>
  struct tuple_covers<pat::detail::all_pattern<Ps...>, S, I>
      : std::bool_constant<(
            tuple_covers<canonical_t<Ps>, S, I>::value && ...)> {};
  template <typename Tag, typename Sub, typename S, std::size_t I>
  struct tuple_covers<pat::detail::binding_as_pattern<Tag, Sub>,
                      S,
                      I> : tuple_covers<canonical_t<Sub>, S, I> {};

  template <typename P, typename S, std::size_t I>
  struct covers<P,
                S,
                I,
                std::enable_if_t<tuple_states<S>::checkable>>
      : tuple_covers<canonical_t<P>, S, I> {};

  // --- Variants and nullable subjects whose values have states of
  // their own: state I is the pair (outer, inner) of an alternative,
  // or of empty (0) and present (1), and a state of that value, so
  // that is<T>(p) or some(p) covers the states that p covers. When
  // the values have one state each, or there would be more than
  // max_states, the states stay one per alternative or presence and
  // only a subpattern that matches every value covers one.

  // Sum of Ns..., at most max_states + 1.
  template <std::size_t... Ns>
  inline constexpr std::size_t states_sum = ((Ns > max_states
                                                  ? max_states + 1
                                                  : Ns)
                                             + ... + 0);

  template <typename S, typename>
  struct nested_states {
    static constexpr bool split = false;
  };

  template <typename V, typename Seq>
  struct variant_states_of;
  template <typename V, std::size_t... A>
  struct variant_states_of<V, std::index_sequence<A...>> {
    template <std::size_t J>
    using alt_t = std::variant_alternative_t<J, V>;
    static constexpr std::size_t
        nested                  = states_sum<states_of<alt_t<A>>...>;
    static constexpr bool split = nested > sizeof...(A)
                                  && nested <= max_states;
    static constexpr std::size_t count = split ? nested
                                               : sizeof...(A);

    template <std::size_t J>
    static constexpr std::size_t size = split ? states_of<alt_t<J>>
                                              : 1;
    // First state of alternative J.
    template <std::size_t J>
    static constexpr std::size_t first = (0 + ...
                                          + (A < J ? size<A> : 0));
    template <std::size_t I>
    static constexpr std::size_t outer = (0 + ...
                                          + (first<A + 1> <= I ? 1
                                                               : 0));
    template <std::size_t I>
    static constexpr std::size_t inner = I - first<outer<I>>;
    template <std::size_t I>
    using value_t = alt_t<outer<I>>;

    template <std::size_t I>
    using name = std::conditional_t<
        (size<outer<I>> > 1),
        exhaustiveness::alternative<
            outer<I>,
            value_t<I>,
            typename state_name<value_t<I>, inner<I>>::type>,
        exhaustiveness::alternative<outer<I>, value_t<I>>>;
  };
  template <typename... Ts>
  struct nested_states<std::variant<Ts...>>
      : variant_states_of<std::variant<Ts...>,
                          std::index_sequence_for<Ts...>> {};

  template <typename S>
  struct nested_states<
      S,
      std::enable_if_t<pat::detail::is_nullable<S>::value>> {
    using pointee_t = meta::remove_cvref_t<
        decltype(*std::declval<S &>())>;
    static constexpr bool split = states_of<pointee_t> > 1
                                  && states_of<pointee_t>
                                         < max_states;
    static constexpr std::size_t
        count = split ? 1 + states_of<pointee_t> : 2;
    template <std::size_t I>
    using value_t = pointee_t;
    template <std::size_t I>
    static constexpr std::size_t inner = split && I > 0 ? I - 1 : 0;

    template <std::size_t I>
    using name = std::conditional_t<
        I == 0,
        pat::detail::none_pattern,
        std::conditional_t<
            split,
            exhaustiveness::some<
                typename state_name<pointee_t, inner<I>>::type>,
            pat::detail::some_factory>>;
  };

  template <typename P, typename S, std::size_t I, typename = void>
  struct covers_presence : std::bool_constant<is_total_v<P, S>> {};
  template <typename S, std::size_t I>
  struct covers_presence<pat::detail::none_pattern, S, I>
      : std::bool_constant<I == 0> {};
  template <typename Sub, typename S, std::size_t I>
  struct covers_presence<pat::detail::some_pattern<Sub>, S, I>
      : std::conjunction<std::bool_constant<I != 0>,
                         subpattern_covers<Sub, S, I>> {};
  template <typename Tag, typename Sub, typename S, std::size_t I>
  struct covers_presence<pat::detail::binding_as_pattern<Tag, Sub>,
                         S,
                         I>
      : covers_presence<canonical_t<Sub>, S, I> {};
  template <typename... Ps, typename S, std::size_t I>
  struct covers_presence<pat::detail::any_pattern<Ps...>, S, I>
      : std::bool_constant<(
            covers_presence<canonical_t<Ps>, S, I>::value || ...)> {
  };
  template <typename... Ps, typename S, std::size_t I>
  struct covers_presence<pat::detail::all_pattern<Ps...>, S, I>
      : std::bool_constant<(
            covers_presence<canonical_t<Ps>, S, I>::value && ...)> {
  };

  template <typename P, typename S, std::size_t I>
  struct covers<P,
                S,
                I,
                std::enable_if_t<pat::detail::is_nullable<S>::value>>
      : covers_presence<canonical_t<P>, S, I> {};

  // --- Integers in a domain on<within<L, H>>: the bounds of the
  // cases' intervals cut [L, H) into pieces, one state each, so that
  // eq<V> and range<A, B> cover whole states. Nothing is
  // instantiated per integer.

  template <typename S, auto L, auto H>
  struct interval_domain {
    using subject_type             = S;
    using value_type               = decltype(L);
    static constexpr value_type lo = L;
    static constexpr value_type hi = H;

    // v, an integer of any type, moved into [L, H].
    template <auto V>
    static constexpr value_type
        clamp = pat::detail::int_less(V, L)
                    ? L
                    : (pat::detail::int_less(V, H)
                           ? static_cast<value_type>(V)
                           : H);
  };

  // The bounds of the intervals a pattern names, inside the domain.
  template <typename P, typename D, typename = void>
  struct pattern_bounds {
    using type = std::integer_sequence<typename D::value_type>;
  };
  template <typename P, typename D>
  using pattern_bounds_t = typename pattern_bounds<canonical_t<P>,
                                                   D>::type;

  template <typename T, T... A, T... B>
  auto operator+(std::integer_sequence<T, A...>,
                 std::integer_sequence<T, B...>)
      -> std::integer_sequence<T, A..., B...>;

  template <auto V, typename D>
  struct pattern_bounds<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      D,
      std::enable_if_t<pat::detail::is_integer_v<decltype(V)>>> {
    using T               = typename D::value_type;
    static constexpr T lo = D::template clamp<V>;
    using type            = std::integer_sequence<
                   T,
                   lo,
        pat::detail::in_interval<D::lo, D::hi>(V) ? T(lo + 1) : lo>;
  };
  template <auto A, auto B, typename D>
  struct pattern_bounds<pat::detail::range_pattern<A, B>, D> {
    using type = std::integer_sequence<typename D::value_type,
                                       D::template clamp<A>,
                                       D::template clamp<B>>;
  };
  template <typename Tag, typename Sub, typename D>
  struct pattern_bounds<pat::detail::binding_as_pattern<Tag, Sub>,
                        D> {
    using type = pattern_bounds_t<Sub, D>;
  };
  template <typename Inner, typename Pred, typename D>
  struct pattern_bounds<pat::mod::guarded_pattern<Inner, Pred>, D> {
    using type = pattern_bounds_t<Inner, D>;
  };
  template <typename... Ps, typename D>
  struct pattern_bounds<pat::detail::any_pattern<Ps...>, D> {
    using type = decltype((
        std::integer_sequence<typename D::value_type>{} + ...
        + pattern_bounds_t<Ps, D>{}));
  };
  template <typename... Ps, typename D>
  struct pattern_bounds<pat::detail::all_pattern<Ps...>, D>
      : pattern_bounds<pat::detail::any_pattern<Ps...>, D> {};

  // Point P of the domain is matched by every case that covers its
  // state, or by any that may match it.
  template <typename P, typename D, auto Point, typename = void>
  struct covers_point
      : std::bool_constant<is_total_v<P, typename D::subject_type>> {
  };
  template <auto V, typename D, auto Point>
  struct covers_point<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      D,
      Point,
      std::enable_if_t<pat::detail::is_integer_v<decltype(V)>>>
      : std::bool_constant<!pat::detail::int_less(V, Point)
                           && !pat::detail::int_less(Point, V)> {};
  template <auto A, auto B, typename D, auto Point>
  struct covers_point<pat::detail::range_pattern<A, B>, D, Point>
      : std::bool_constant<pat::detail::in_interval<A, B>(Point)> {};
  template <typename Tag, typename Sub, typename D, auto Point>
  struct covers_point<pat::detail::binding_as_pattern<Tag, Sub>,
                      D,
                      Point>
      : covers_point<canonical_t<Sub>, D, Point> {};
  template <typename... Ps, typename D, auto Point>
  struct covers_point<pat::detail::any_pattern<Ps...>, D, Point>
      : std::bool_constant<(
            covers_point<canonical_t<Ps>, D, Point>::value || ...)> {
  };
  template <typename... Ps, typename D, auto Point>
  struct covers_point<pat::detail::all_pattern<Ps...>, D, Point>
      : std::bool_constant<(
            covers_point<canonical_t<Ps>, D, Point>::value && ...)> {
  };

  // The states: the distinct bounds in increasing order, from L,
  // each up to the next one.
  template <typename D, typename Bounds>
  struct interval_cuts;
  template <typename D, typename T, T... Bs>
  struct interval_cuts<D, std::integer_sequence<T, Bs...>> {
    template <T Cur>
    static constexpr T next = (std::min)(
        {D::hi, (Cur < Bs ? Bs : D::hi)...});
  };

  template <typename D, typename... Ps>
  struct interval_states {
    using domain = D;
    using T      = typename D::value_type;
    using cuts   = interval_cuts<D,
                                 decltype((
                                   std::integer_sequence<T>{} + ...
                                   + pattern_bounds_t<Ps, D>{}))>;
  };

  template <typename S>
  struct is_interval_states : std::false_type {};
  template <typename D, typename... Ps>
  struct is_interval_states<interval_states<D, Ps...>>
      : std::true_type {};

  // Start of state I.
  template <typename States, std::size_t I>
  struct interval_start
      : std::integral_constant<
            typename States::T,
            States::cuts::template next<
                interval_start<States, I - 1>::value>> {};
  template <typename States>
  struct interval_start<States, 0>
      : std::integral_constant<typename States::T,
                               States::domain::lo> {};

  template <typename States,
            std::size_t I = 0,
            bool          = (interval_start<States, I>::value
                    < States::domain::hi)>
  struct interval_count : interval_count<States, I + 1> {};
  template <typename States, std::size_t I>
  struct interval_count<States, I, false>
      : std::integral_constant<std::size_t, I> {};

  template <typename D, typename... Qs>
  struct state_count<interval_states<D, Qs...>>
      : interval_count<interval_states<D, Qs...>> {};

  template <typename P, typename D, typename... Qs, std::size_t I>
  struct covers<P, interval_states<D, Qs...>, I>
      : covers_point<
            canonical_t<P>,
            D,
            interval_start<interval_states<D, Qs...>, I>::value> {};

  // A literal of another signedness than the subject may compare
  // equal to a value it does not equal, after conversion.
  template <auto V, typename D, typename... Qs, std::size_t I>
  struct may_match<
      pat::detail::static_literal_pattern<V, std::equal_to<>>,
      interval_states<D, Qs...>,
      I>
      : std::disjunction<
            std::bool_constant<
                !pat::detail::is_integer_v<decltype(V)>
                || std::is_signed_v<decltype(V)>
                       != std::is_signed_v<
                           typename D::subject_type>>,
            covers_point<
                pat::detail::static_literal_pattern<V,
                                                    std::equal_to<>>,
                D,
                interval_start<interval_states<D, Qs...>,
                               I>::value>> {};
  template <auto A,
            auto B,
            typename D,
            typename... Qs,
            std::size_t I>
  struct may_match<pat::detail::range_pattern<A, B>,
                   interval_states<D, Qs...>,
                   I>
      : covers_point<
            pat::detail::range_pattern<A, B>,
            D,
            interval_start<interval_states<D, Qs...>, I>::value> {};

  // A case that can match no integer of the domain can never be
  // selected either.
  template <typename D,
            typename... Qs,
            typename Ps,
            std::size_t K,
            std::size_t... I>
  struct redundant_at<interval_states<D, Qs...>,
                      Ps,
                      K,
                      std::index_sequence<I...>>
      : std::conjunction<
            unreachable_in<interval_states<D, Qs...>, Ps, K, I>...> {
  };

  template <typename D, typename... Qs, std::size_t I>
  struct state_name<interval_states<D, Qs...>, I> {
    static constexpr auto
        lo = interval_start<interval_states<D, Qs...>, I>::value;
    static constexpr auto
        hi     = interval_states<D, Qs...>::cuts::template next<lo>;
    using type = std::conditional_t<lo + 1 == hi,
                                    exhaustiveness::value<lo>,
                                    exhaustiveness::range<lo, hi>>;
  };

  // The type whose states the coverage checks use: the subject, or
  // the states of a within<L, H> domain.
  template <typename Domain, typename S, typename... Cases>
  struct coverage_subject {
    using type = S;
  };
  template <typename IS,
            auto L,
            auto H,
            typename S,
            typename... Cases>
  struct coverage_subject<interval_domain<IS, L, H>, S, Cases...> {
    using type = interval_states<interval_domain<IS, L, H>,
                                 traits::case_pattern_t<Cases>...>;
  };

} // namespace ptn::detail::core::common::detail::coverage

namespace ptn::detail::core::common::detail {

  // Not templates, so that each check is one piece of code.
  inline void throw_if_valueless(bool valueless) {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    if (valueless)
      throw std::bad_variant_access{};
#endif
  }

  template <typename S, std::size_t... J>
  void throw_unmatched_elements(const S &s,
                                std::index_sequence<J...>) {
    (detail::throw_unmatched(pat::detail::tuple_get<J>(s)), ...);
  }

  template <typename S>
  void throw_unmatched(const S &s) {
    if constexpr (coverage::is_variant<S>::value) {
      throw_if_valueless(s.valueless_by_exception());
      if constexpr (coverage::nested_states<S>::split)
        std::visit([](const auto &v) { detail::throw_unmatched(v); },
                   s);
    }
    else if constexpr (pat::detail::is_nullable<S>::value) {
      if constexpr (coverage::nested_states<S>::split)
        if (s)
          detail::throw_unmatched(*s);
    }
    else if constexpr (enums::is_listed_v<S>)
      require_domain(enums::contains<S>(
          s, std::make_index_sequence<enums::count_v<S>>{}));
    else if constexpr (coverage::tuple_states<S>::checkable)
      throw_unmatched_elements(
          s, std::make_index_sequence<std::tuple_size<S>::value>{});
  }

} // namespace ptn::detail::core::common::detail
