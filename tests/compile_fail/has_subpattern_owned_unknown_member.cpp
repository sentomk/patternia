#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

struct Other {
  int z;
};

// The same check for an owned subject, whose bindings are deduced on
// a separate path.
// EXPECT_ERROR: [Patternia.has]: Subject does not expose
// FORBID_ERROR: pointer to member type
// FORBID_ERROR: left hand operand to .*
int main() {
  using namespace ptn;
  return match(Point{1, 2}) | on(has<&Other::z>(0) >> 1, _ >> 0);
}
