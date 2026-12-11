#pragma once

// `_[cond]`: a guard on the wildcard, which binds nothing.
//
// The definition needs both `_` and `bnd`, so it lives here rather
// than in wildcard.hpp, which bind.hpp depends on.

#include <tuple>
#include <utility>

#include "ptn/pattern/base/pattern_base.hpp"
#include "ptn/pattern/bind.hpp"
#include "ptn/pattern/wildcard.hpp"

namespace ptn::detail::pat {
  namespace detail {
    // `_[cond]`: the guard `bnd[cond]` with its binding dropped. It
    // matches a value that satisfies cond and binds nothing, so at a
    // member or element position the handler still receives the
    // narrowed value, and it is never a fallback.
    template <typename Guarded>
    struct wildcard_guard_pattern
        : base::pattern_base<wildcard_guard_pattern<Guarded>> {
      Guarded guarded;

      constexpr explicit wildcard_guard_pattern(Guarded g)
          : guarded(std::move(g)) {
      }

      template <typename Subject>
      constexpr bool match(const Subject &subject) const {
        return guarded.match(subject);
      }

      template <typename Subject>
      constexpr auto bind(const Subject &) const noexcept {
        return std::tuple<>{};
      }
    };

    template <typename Pred>
    constexpr auto wildcard_t::operator[](Pred &&pred) const {
      using guarded_t = decltype(bnd[std::forward<Pred>(pred)]);
      return wildcard_guard_pattern<guarded_t>(
          bnd[std::forward<Pred>(pred)]);
    }
  } // namespace detail

} // namespace ptn::detail::pat
