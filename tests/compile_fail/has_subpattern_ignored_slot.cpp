#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

// _ign slots exist for structured-binding names; with subpatterns,
// `_` says the same thing.
// EXPECT_ERROR: [Patternia.has]: has<...>(...) does not accept _ign
int main() {
  using namespace ptn;
  return match(Point{1, 2})
         | on(has<&Point::x, pat::_ign>(0, 0) >> 1, _ >> 0);
}
