#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

int main() {
  PTN_BIND(Point, x, y);
}
