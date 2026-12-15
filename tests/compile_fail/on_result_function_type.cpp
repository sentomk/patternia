// EXPECT_ERROR: [Patternia.match]: match<R>(...) needs R to be void
// EXPECT_ERROR: an object type or a reference
// FORBID_ERROR: does not convert to the result type
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn;
  int value = 1;
  // A function type cannot be returned; a function pointer can.
  match<int()>(value) | on(_ >> 1);
}
