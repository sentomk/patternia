// Codegen probe: eight runtime literals plus a wildcard.
//
// `eq<>(...)` values are compared in order. The case pack must still
// stay out of memory. See scripts/check_codegen.py.

#include <ptn/patternia.hpp>

extern "C" int ptn_codegen_probe(int x) {
  using namespace ptn;
  return match(x)
         | on(eq<>(1) >> 11,
              eq<>(2) >> 22,
              eq<>(3) >> 33,
              eq<>(4) >> 44,
              eq<>(5) >> 55,
              eq<>(6) >> 66,
              eq<>(7) >> 77,
              eq<>(8) >> 88,
              _ >> 0);
}
