#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

// tup(...) needs a tuple-like subject; a struct takes has<...>(...).
// EXPECT_ERROR: [Patternia.tup]: tup(...) needs a tuple-like
// FORBID_ERROR: no matching function
int main() {
  using namespace ptn;
  Point p{1, 2};
  return match(p) | on(tup(0, _) >> 1, _ >> 0);
}
