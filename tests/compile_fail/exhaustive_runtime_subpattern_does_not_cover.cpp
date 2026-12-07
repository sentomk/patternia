#include <ptn/patternia.hpp>

#include <variant>

struct Point {
  int x;
  int y;
};

// A runtime literal in a subpattern can fail, so is<Point>(...) with
// it does not cover Point.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: alternative<1
int main() {
  using namespace ptn;
  std::variant<int, Point> v = 1;
  return match(v)
         | on(is<int> >> 1, is<Point>(has<&Point::x>(0)) >> 2);
}
