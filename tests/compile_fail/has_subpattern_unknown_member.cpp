#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

struct Other {
  int z;
};

// A member of another type gets the library diagnostic, not a
// pointer-to-member error from inside the engine.
// EXPECT_ERROR: [Patternia.has]: Subject does not expose
// FORBID_ERROR: pointer to member type
// FORBID_ERROR: left hand operand to .*
int main() {
  using namespace ptn;
  Point p{1, 2};
  return match(p) | on(has<&Other::z>(0) >> 1, _ >> 0);
}
