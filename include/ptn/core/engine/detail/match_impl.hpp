#pragma once

// Core evaluation logic for a sequence of cases.
//
// This header contains the match implementation that delegates to
// the common evaluation logic for pattern matching.

#include <utility>

#include "ptn/core/common/eval.hpp"
#include "ptn/core/common/inline.hpp"

namespace ptn::detail::core::engine::detail {

  struct match_impl {

    // Evaluate the tuple of cases against a subject.
    // Delegates to the common evaluation logic for actual pattern
    // matching.
    template <typename Result,
              typename TV,
              typename CasesTuple,
              typename Otherwise>
    PTN_DETAIL_ALWAYS_INLINE static constexpr Result
    eval(TV          &subject,
         CasesTuple &&cases,
         Otherwise  &&otherwise_handler) {
      return core::common::eval_cases_typed<Result>(
          subject,
          std::forward<CasesTuple>(cases),
          std::forward<decltype(otherwise_handler)>(
              otherwise_handler));
    }
  };

} // namespace ptn::detail::core::engine::detail
