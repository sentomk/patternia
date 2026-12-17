#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

int main() {
  auto [x, y] = ptn::has<&Point::x, &Point::y>;
  (void) x;
  (void) y;
}
