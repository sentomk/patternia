// Codegen probe: member subpatterns on an owned subject.
//
// The owned path visits one member after another through
// continuations; it must still compile to the same member reads and
// comparisons as the hand-written chain. See
// scripts/check_codegen.py.

#include <ptn/patternia.hpp>

namespace {
  struct Point {
    int x;
    int y;
  };
} // namespace

extern "C" int ptn_codegen_probe(const Point *p) {
  using namespace ptn;
  constexpr auto pt = has<&Point::x, &Point::y>;
  return match(Point(*p))
         | on(
             pt(0, 0) >> 1,
             pt($, 0) >> [](int x) { return x * 2; },
             pt($, $)[([](int x, int y) { return x == y; })] >> 3,
             _ >> -1);
}

extern "C" int ptn_codegen_reference(const Point *p) {
  if (p->x == 0 && p->y == 0)
    return 1;
  if (p->y == 0)
    return p->x * 2;
  if (p->x == p->y)
    return 3;
  return -1;
}
