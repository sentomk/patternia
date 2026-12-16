// Codegen probe: eight constant literals over a span of 64, plus a
// wildcard.
//
// A span more than four but at most eight times the number of
// literals selects the literal_runtime_dense plan, which indexes the
// same switch as the static dense plan. It must compile like the
// `switch` below. Before #206 was fixed, this plan did not compile.
// See scripts/check_codegen.py.

#include <ptn/patternia.hpp>

extern "C" int ptn_codegen_probe(int x) {
  using namespace ptn;
  return match(x)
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

extern "C" int ptn_codegen_reference(int x) {
  switch (x) {
  case 0:
    return 1;
  case 9:
    return 2;
  case 18:
    return 3;
  case 27:
    return 4;
  case 36:
    return 5;
  case 45:
    return 6;
  case 54:
    return 7;
  case 63:
    return 8;
  default:
    return 0;
  }
}
