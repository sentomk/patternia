// Codegen probe: eight constant literals over a span of 64, plus a
// wildcard, on an owned subject.
//
// The literal_runtime_dense plan, as in literal_runtime_dense_8.cpp.
// As for literal_dense_64_owned, GCC may lower the owned match to a
// jump table where a hand-written `switch` gets a lookup table, so
// the probe checks for keyed, inlined code by its size instead. See
// scripts/check_codegen.py.

#include <ptn/patternia.hpp>

extern "C" int ptn_codegen_probe(int x) {
  using namespace ptn;
  return match(int{x})
         | on(eq<0> >> 1,
              eq<9> >> 2,
              eq<18> >> 3,
              eq<27> >> 4,
              eq<36> >> 5,
              eq<45> >> 6,
              eq<54> >> 7,
              eq<63> >> 8,
              _ >> 0);
}
