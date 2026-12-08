#pragma once

#include "ptn/pattern/base/fwd.h"
namespace ptn::detail::pat::base {

  enum class pattern_kind : std::uint8_t {
    literal,
    relational,
    predicate,
    type,
    combinator,
    wildcard,
    unknown
  };

} // namespace ptn::detail::pat::base
