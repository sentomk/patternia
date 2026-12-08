#pragma once

// Structural (decomposition) pattern: `has<...>`.
//
// Provides `has<&T::field...>` to destructure aggregates / records
// by direct non-static data member pointers.

#include <cstddef>
#include <tuple>
#include <utility>
#include <type_traits>

#include "ptn/pattern/base/fwd.h"
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/base/binding_base.hpp"
#include "ptn/pattern/modifiers/guard.hpp"
#include "ptn/pattern/plain_value.hpp"
#include "ptn/core/common/diagnostics.hpp"

namespace ptn::detail::pat {

  // Unified "ignored structural element" placeholder.
  // C++17/20: usable as NTTP (`auto... Ms`) because its type is
  // std::nullptr_t.
  inline constexpr std::nullptr_t _ign = nullptr;

  namespace detail {

    // Extracts the value of a single member pointer from a subject.
    template <auto M, typename Subject>
    constexpr decltype(auto)
    extract_member(const Subject &s) noexcept {
      if constexpr (std::is_null_pointer_v<decltype(M)>) {
        // _ign: ignored slot, never extracted.
        return;
      }
      else {
        return (s.*M);
      }
    }

    // Extracts all non-ignored members into a tuple of references.
    template <typename Subject, auto... Ms>
    constexpr auto extract_members(const Subject &s) noexcept {
      return std::tuple_cat([&]() {
        if constexpr (std::is_null_pointer_v<decltype(Ms)>) {
          return std::tuple<>{};
        }
        else {
          return std::forward_as_tuple(s.*Ms);
        }
      }()...);
    }

    // Implements `has<...>` as a non-binding structural matcher.
    template <auto... Ms>
    struct has_pattern : base::pattern_base<has_pattern<Ms...>> {

      constexpr has_pattern() {
        core::common::static_assert_structural_elements<Ms...>();
      }

      // Performs structural matching.
      // If the member expressions are well-formed, the structure
      // matches. Any access failure is a hard compile-time error by
      // design.
      template <typename Subject>
      constexpr bool match(const Subject &) const noexcept {
        core::common::static_assert_structural_accessible<Subject,
                                                          Ms...>();
        return true;
      }

      // IMPORTANT:
      // `has<>` MUST NOT bind anything.
      // Binding is handled exclusively by `$` and `$(...)`.
      template <typename Subject>
      constexpr auto bind(Subject &&) const noexcept {
        return std::tuple<>{};
      }

      // Creates a guarded structural pattern.
      //
      // The guard predicate receives the extracted members as a
      // tuple for evaluation, but the resulting pattern still does
      // not bind any values to the handler.
      //
      // Usage:
      //   has<&Pkt::len>[_ == 0] >> handle_empty
      template <typename Pred>
      constexpr auto operator[](Pred &&pred) const;

      // Attaches one subpattern per listed member (experimental):
      //   has<&Point::x, &Point::y>(0, _)
      // A plain value is treated as lit(value).
      template <typename... Ps>
      constexpr auto operator()(Ps &&...ps) const;
    };

    // Structural pattern with guard: matches when the guard
    // predicate holds over the extracted members, but does not bind
    // any values.
    //
    // Template parameters:
    //   HasPat: The underlying has_pattern<Ms...> type.
    //   Pred:   The guard predicate type.
    template <typename HasPat, typename Pred>
    struct has_guarded_pattern
        : base::pattern_base<has_guarded_pattern<HasPat, Pred>> {
      Pred pred;

      // Constrained so it cannot hide the copy/move constructors
      // (bugprone-forwarding-reference-overload).
      template <
          typename P,
          std::enable_if_t<
              !std::is_same_v<std::decay_t<P>, has_guarded_pattern>,
              int> = 0>
      constexpr explicit has_guarded_pattern(P &&p)
          : pred(std::forward<P>(p)) {
      }

      template <typename Subject>
      constexpr bool match(const Subject &s) const {
        // Delegate structural accessibility check to has_pattern.
        HasPat{}.match(s);
        auto members = extract_members_from_has(HasPat{}, s);
        return static_cast<bool>(pred(members));
      }

      template <typename Subject>
      constexpr auto bind(Subject &&) const noexcept {
        return std::tuple<>{};
      }
    };

    // Extracts members from a has_pattern's member pointer list.
    template <auto... Ms, typename Subject>
    constexpr auto
    extract_members_from_has(has_pattern<Ms...>,
                             const Subject &s) noexcept {
      return extract_members<Subject, Ms...>(s);
    }

    // Deferred definition of has_pattern::operator[].
    // PTN_BIND member placeholders in the guard are resolved
    // against this pattern's member list.
    template <auto... Ms>
    template <typename Pred>
    constexpr auto
    has_pattern<Ms...>::operator[](Pred &&pred) const {
      auto resolved = pat::mod::resolve_pred(
          pat::mod::member_list<Ms...>{}, std::forward<Pred>(pred));
      return has_guarded_pattern<has_pattern<Ms...>,
                                 decltype(resolved)>{
          std::move(resolved)};
    }

    // Empty base for a member-subpattern pattern whose subpatterns
    // bind nothing.
    struct has_sub_non_binding_base {};

    // `has<Ms...>(ps...)`: matches when each listed member matches
    // its subpattern, in the order written. Binds the bindings of
    // the subpatterns, concatenated left to right. It is a binding
    // pattern, and so takes a guard, when any subpattern binds.
    template <typename Subs, auto... Ms>
    struct has_sub_pattern;

    template <typename... Ps, auto... Ms>
    struct has_sub_pattern<std::tuple<Ps...>, Ms...>
        : base::pattern_base<
              has_sub_pattern<std::tuple<Ps...>, Ms...>>,
          std::conditional_t<
              (traits::is_binding_pattern_v<Ps> || ...),
              base::binding_pattern_base<
                  has_sub_pattern<std::tuple<Ps...>, Ms...>>,
              has_sub_non_binding_base> {
      static_assert(sizeof...(Ps) == sizeof...(Ms));

      std::tuple<Ps...> subpatterns;

      constexpr explicit has_sub_pattern(std::tuple<Ps...> subs)
          : subpatterns(std::move(subs)) {
      }

      // A subject without the listed members gets the library
      // diagnostic only: the member accesses below are not
      // instantiated for it.
      template <typename Subject>
      static constexpr bool
          accessible = (core::common::detail::
                            has_member_access<Subject, Ms>::value
                        && ...);

      template <typename Subject>
      constexpr bool match(const Subject &subject) const {
        core::common::static_assert_structural_accessible<Subject,
                                                          Ms...>();
        if constexpr (accessible<Subject>) {
          return match_members(subject,
                               std::index_sequence_for<Ps...>{});
        }
        else {
          return false;
        }
      }

      template <typename Subject>
      constexpr auto bind(const Subject &subject) const {
        core::common::static_assert_structural_accessible<Subject,
                                                          Ms...>();
        if constexpr (accessible<Subject>) {
          return bind_members(subject,
                              std::index_sequence_for<Ps...>{});
        }
        else {
          return std::tuple<>{};
        }
      }

    private:
      template <typename Subject, std::size_t... I>
      constexpr bool match_members(const Subject &subject,
                                   std::index_sequence<I...>) const {
        return (std::get<I>(subpatterns).match(subject.*Ms) && ...);
      }

      template <typename Subject, std::size_t... I>
      constexpr auto bind_members(const Subject &subject,
                                  std::index_sequence<I...>) const {
        return std::tuple_cat(
            std::get<I>(subpatterns).bind(subject.*Ms)...);
      }
    };

    // Deferred definition of has_pattern::operator().
    template <auto... Ms>
    template <typename... Ps>
    constexpr auto has_pattern<Ms...>::operator()(Ps &&...ps) const {
      constexpr bool one_subpattern_per_member = sizeof...(Ps)
                                                 == sizeof...(Ms);
      static_assert(
          one_subpattern_per_member,
          "[Patternia.has]: has<...>(...) takes exactly one "
          "subpattern per listed member. Tip: write _ for a member "
          "that may hold any value.");
      constexpr bool
          no_ignored_slot = (!std::is_null_pointer_v<decltype(Ms)>
                             && ...);
      static_assert(
          no_ignored_slot,
          "[Patternia.has]: has<...>(...) does not accept _ign "
          "slots. "
          "Tip: list only the members you match and write _ for a "
          "member that may hold any value.");
      if constexpr (one_subpattern_per_member && no_ignored_slot) {
        using subs_t = std::tuple<
            base::canonical_pattern_t<base::as_pattern_t<Ps>>...>;
        return has_sub_pattern<subs_t, Ms...>(
            subs_t(base::canonical_pattern_t<base::as_pattern_t<Ps>>(
                base::as_pattern(std::forward<Ps>(ps)))...));
      }
      else {
        return *this;
      }
    }

    // Number of members of Ms... that are not `_ign` slots.
    template <auto... Ms>
    inline constexpr std::size_t
        bound_member_count_v = ((std::is_null_pointer_v<decltype(Ms)>
                                     ? std::size_t{0}
                                     : std::size_t{1})
                                + ... + std::size_t{0});

    template <auto M>
    struct member_constant {
      static constexpr auto value = M;
    };

    // The I-th member of Ms... that is not an `_ign` slot.
    template <std::size_t I, auto... Ms>
    struct nth_bound_member;

    // Keep invalid indices well-formed here so the public tuple
    // protocol reports only its own bounds diagnostic. This also
    // handles patterns with no non-ignored members.
    template <std::size_t I>
    struct nth_bound_member<I> : member_constant<nullptr> {};

    template <std::size_t I, auto M, auto... Rest>
    struct nth_bound_member<I, M, Rest...>
        : std::conditional_t<
              std::is_null_pointer_v<decltype(M)>,
              nth_bound_member<I, Rest...>,
              std::conditional_t<I == 0,
                                 member_constant<M>,
                                 nth_bound_member<I - 1, Rest...>>> {
    };

    // Makes `has<...>` tuple-like, so that
    //   auto [x, y] = has<&P::x, &P::y>;
    // declares one member-anchored placeholder per non-ignored
    // member, in the order the members are listed. `get` is found
    // through argument-dependent lookup.
    template <std::size_t I, auto... Ms>
    [[deprecated("[Patternia.has.get]: deprecated in v0.10, "
                 "removed in v1.0. Use member subpatterns instead, "
                 "e.g. has<&Point::x, &Point::y>($, $).")]]
    constexpr auto get(const has_pattern<Ms...> &) noexcept {
      static_assert(
          I < bound_member_count_v<Ms...>,
          "[Patternia.has]: member index is out of range.");
      return pat::mod::member_t<nth_bound_member<I, Ms...>::value>{};
    }

  } // namespace detail

  // Public API.
  template <auto... Ms>
  inline constexpr detail::has_pattern<Ms...> has{};

} // namespace ptn::detail::pat

namespace ptn::detail::pat::base {

  template <auto... Ms, typename Subject>
  struct default_binding_args<pat::detail::has_pattern<Ms...>,
                              Subject> {
    using type = std::tuple<>;
  };

  template <typename HasPat, typename Pred, typename Subject>
  struct default_binding_args<
      pat::detail::has_guarded_pattern<HasPat, Pred>,
      Subject> {
    using type = std::tuple<>;
  };

  // Member subpatterns bind what their subpatterns bind, in order.
  template <typename Subs, auto... Ms, typename Subject>
  struct default_binding_args<
      pat::detail::has_sub_pattern<Subs, Ms...>,
      Subject> {
    using type = decltype(std::declval<
                              const pat::detail::
                                  has_sub_pattern<Subs, Ms...> &>()
                              .bind(
                                  std::declval<const Subject &>()));
  };
} // namespace ptn::detail::pat::base

// `has<...>` is tuple-like: one element per non-ignored member.
// (`struct`, as in the standard library, to avoid
// -Wmismatched-tags.)
namespace std {

  template <auto... Ms>
  struct tuple_size<ptn::detail::pat::detail::has_pattern<Ms...>>
      : integral_constant<
            size_t,
            ptn::detail::pat::detail::bound_member_count_v<Ms...>> {
  };

  template <size_t I, auto... Ms>
  struct tuple_element<
      I,
      ptn::detail::pat::detail::has_pattern<Ms...>> {
    static_assert(
        I < ptn::detail::pat::detail::bound_member_count_v<Ms...>,
        "[Patternia.has]: member index is out of range.");
    using type = ptn::detail::pat::mod::member_t<
        ptn::detail::pat::detail::nth_bound_member<I, Ms...>::value>;
  };

} // namespace std
