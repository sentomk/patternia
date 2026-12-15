#pragma once

// The subpattern forms of `eq`, `eq<>(p)` and `eq<V>(p)`. They need
// the owned and coverage evaluators, which depend on lit.hpp.

#include <tuple>
#include <type_traits>
#include <utility>

#include "ptn/core/common/exhaustiveness.hpp"
#include "ptn/core/common/owned_eval.hpp"
#include "ptn/pattern/lit.hpp"
#include "ptn/pattern/type.hpp"

namespace ptn::detail::pat::detail {

  // A pattern stays as it is; any other value lit accepts is
  // compared.
  template <typename P>
  constexpr auto eq_subpattern(P &&p) {
    if constexpr (std::is_base_of_v<base::pattern_tag,
                                    std::decay_t<P>>) {
      return std::decay_t<P>(std::forward<P>(p));
    }
    else {
      return pat::lit(std::forward<P>(p));
    }
  }

  template <typename P>
  using eq_subpattern_t = decltype(eq_subpattern(std::declval<P>()));

  // `eq<V>(p)`: equal to V and matching p, which gives the bindings.
  template <typename Literal, typename Sub>
  struct eq_sub_pattern
      : base::pattern_base<eq_sub_pattern<Literal, Sub>>,
        std::conditional_t<
            traits::is_binding_pattern_v<Sub>,
            base::binding_pattern_base<eq_sub_pattern<Literal, Sub>>,
            non_binding_base> {
    Literal literal;
    Sub     subpattern;

    constexpr eq_sub_pattern(Literal l, Sub sub)
        : literal(std::move(l)), subpattern(std::move(sub)) {
    }

    template <typename S>
    constexpr bool match(const S &subject) const {
      return literal.match(subject) && subpattern.match(subject);
    }

    template <typename S>
    constexpr decltype(auto) bind(const S &subject) const {
      return subpattern.bind(subject);
    }
  };

  template <typename P>
  constexpr auto eq_runtime::operator()(P &&p) const {
    return eq_subpattern(std::forward<P>(p));
  }

  template <auto V, typename Cmp>
  template <typename P>
  constexpr auto
  static_literal_pattern<V, Cmp>::operator()(P &&p) const {
    return eq_sub_pattern<static_literal_pattern,
                          eq_subpattern_t<P>>(
        *this, eq_subpattern(std::forward<P>(p)));
  }

#if PTN_DETAIL_CXX20_EQ
  template <eq_constant V>
  template <typename P>
  constexpr auto static_text_pattern<V>::operator()(P &&p) const {
    return eq_sub_pattern<static_text_pattern, eq_subpattern_t<P>>(
        *this, eq_subpattern(std::forward<P>(p)));
  }
#endif

} // namespace ptn::detail::pat::detail

namespace ptn::detail::pat::base {

  template <typename L, typename Sub, typename S>
  struct default_binding_args<pat::detail::eq_sub_pattern<L, Sub>, S>
      : binding_args<Sub, S> {};

  template <typename L, typename Sub, typename S>
  struct default_narrowed_subject<
      pat::detail::eq_sub_pattern<L, Sub>,
      S> : narrowed_subject<Sub, S> {};

  template <typename L, typename Sub>
  struct guard_resolver<pat::detail::eq_sub_pattern<L, Sub>>
      : guard_resolver<Sub> {};

} // namespace ptn::detail::pat::base

namespace ptn::detail::core::common::detail {

  // The literal is tested first, so p moves only from a match.
  template <typename L, typename Sub>
  struct owned_pattern<pat::detail::eq_sub_pattern<L, Sub>> {
    template <typename S>
    using bindings = typename owned_pattern<Sub>::template bindings<
        S>;

    template <typename P, typename S, typename Hit, typename Miss>
    PTN_DETAIL_ALWAYS_INLINE static constexpr decltype(auto)
    visit(P &pattern, S &subject, Hit &&hit, Miss &&miss) {
      if (!std::as_const(pattern.literal)
               .match(std::as_const(subject)))
        return std::forward<Miss>(miss)();
      return owned_pattern<Sub>::visit(pattern.subpattern,
                                       subject,
                                       std::forward<Hit>(hit),
                                       std::forward<Miss>(miss));
    }
  };

} // namespace ptn::detail::core::common::detail

namespace ptn::detail::core::common::detail::coverage {

  // `eq<V>(p)` can match only where both eq<V> and p can.
  template <typename L, typename Sub, typename S, std::size_t I>
  struct may_match<pat::detail::eq_sub_pattern<L, Sub>, S, I>
      : std::bool_constant<may_match_v<L, S, I>
                           && may_match_v<Sub, S, I>> {};

  template <typename L, typename Sub, typename E, std::size_t I>
  struct covers_enum<pat::detail::eq_sub_pattern<L, Sub>, E, I>
      : std::conjunction<std::bool_constant<is_total_v<Sub, E>>,
                         covers_enum<L, E, I>> {};

  // `eq<V>(p)` covers what eq<V> covers when p matches every value.
  template <typename L, typename Sub, typename S, bool B>
  struct covers_state<pat::detail::eq_sub_pattern<L, Sub>, S, B>
      : std::conjunction<std::bool_constant<is_total_v<Sub, S>>,
                         covers_state<L, S, B>> {};

} // namespace ptn::detail::core::common::detail::coverage
