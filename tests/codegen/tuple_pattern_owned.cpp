// Codegen probe: tuple pattern on an owned pair.
//
// Literal, wildcard and binding elements must compile to the same
// element reads and comparisons as the hand-written chain.
//
// The owned path visits one element after another through
// continuations; it must still compile to the same comparisons.
// See scripts/check_codegen.py.

#include <ptn/patternia.hpp>

#include <utility>

extern "C" int ptn_codegen_probe(const std::pair<int, int> *p) {
  using namespace ptn;
  return match(std::pair<int, int>(*p))
         | on(
             tup(0, 0) >> 15,
             tup(0, _) >> 3,
             tup(_, 0) >> 5,
             tup($, $) >> [](int a, int b) { return a * 10 + b; });
}

extern "C" int ptn_codegen_reference(const std::pair<int, int> *p) {
  if (p->first == 0 && p->second == 0)
    return 15;
  if (p->first == 0)
    return 3;
  if (p->second == 0)
    return 5;
  return p->first * 10 + p->second;
}
