#include "ptn/patternia.hpp"

namespace {
  constexpr int ct_lit_rdense(int v) noexcept {
    using namespace ptn;
    return match(v)
           | on(ptn::eq<>(0) >> 0,
                ptn::eq<>(7) >> 7,
                ptn::eq<>(14) >> 14,
                ptn::eq<>(21) >> 21,
                ptn::eq<>(28) >> 28,
                ptn::eq<>(35) >> 35,
                ptn::eq<>(42) >> 42,
                ptn::eq<>(49) >> 49,
                ptn::eq<>(56) >> 56,
                ptn::eq<>(63) >> 63,
                ptn::eq<>(70) >> 70,
                ptn::eq<>(77) >> 77,
                ptn::eq<>(84) >> 84,
                ptn::eq<>(91) >> 91,
                ptn::eq<>(98) >> 98,
                _ >> 0);
  }

  static_assert(ct_lit_rdense(0) == 0, "");
  static_assert(ct_lit_rdense(49) == 49, "");
  static_assert(ct_lit_rdense(98) == 98, "");
  static_assert(ct_lit_rdense(-1) == 0, "");
  static_assert(ct_lit_rdense(99) == 0, "");
  static_assert(ct_lit_rdense(35) == 35, "");
} // namespace
