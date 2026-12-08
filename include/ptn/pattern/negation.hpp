#pragma once

#include <type_traits>
#include <tuple>
#include <utility>

#include "ptn/pattern/base/fwd.h"
#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/base/pattern_traits.hpp"
#include "ptn/pattern/plain_value.hpp"

namespace ptn::detail::pat {

  namespace detail {
    template <typename P>
    struct negation_pattern
        : base::pattern_base<negation_pattern<P>> {
      P sub;

      constexpr explicit negation_pattern(P p) : sub(std::move(p)) {
      }

      template <typename X>
      constexpr bool match(X const &x) const
          noexcept(noexcept(!sub.match(x))) {
        return !sub.match(x);
      }

      template <typename X>
      constexpr auto bind(const X &) const {
        return std::tuple<>{};
      }
    };
  } // namespace detail

  // A plain value argument is treated as lit(value).
  template <typename P>
  constexpr auto neg(P &&p) {
    return detail::negation_pattern<base::as_pattern_t<P>>(
        base::as_pattern(std::forward<P>(p)));
  }

} // namespace ptn::detail::pat

namespace ptn::detail::pat::base {

  template <typename P, typename Subject>
  struct default_binding_args<pat::detail::negation_pattern<P>,
                              Subject> {
    using type = std::tuple<>;
  };

  // Operator sugar: `!p` is equivalent to `neg(p)`. Only pattern
  // objects participate; guard predicates are excluded so this
  // never collides with boolean logic over predicates.
  //
  // Declared in ptn::detail::pat::base so ADL finds it for every
  // pattern: all patterns derive from base::pattern_base, which
  // makes this namespace associated even though the concrete pattern
  // types live in ptn::detail::pat::detail (ADL does not ascend
  // namespaces).
  template <
      typename P,
      std::enable_if_t<
          std::is_base_of_v<pattern_tag, std::decay_t<P>>
              && !pat::traits::is_guard_predicate_v<std::decay_t<P>>,
          int> = 0>
  constexpr auto operator!(P &&p) {
    return pat::neg(std::forward<P>(p));
  }

} // namespace ptn::detail::pat::base
