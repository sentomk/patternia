#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

// has<...>(...) takes one subpattern per listed member.
// EXPECT_ERROR: [Patternia.has]: has<...>(...) takes exactly one
int main() {
  using namespace ptn;
  return match(Point{1, 2})
         | on(has<&Point::x, &Point::y>(0) >> 1, _ >> 0);
}
