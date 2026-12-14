// Codegen probe: eight runtime literals plus a wildcard, owned
// subject.
//
// `match(rvalue)` owns its subject. Runtime literals are compared
// in order, as for a borrowed subject, but the comparisons must be
// inlined: without that this match keeps the case pack in memory
// and calls out of line. See scripts/check_codegen.py.

#include <ptn/patternia.hpp>

extern "C" int ptn_codegen_probe(int x) {
  using namespace ptn;
  return match(int(x))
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
