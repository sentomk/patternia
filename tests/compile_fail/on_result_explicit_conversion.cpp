// EXPECT_ERROR: [Patternia.match]: a handler's result does not
// EXPECT_ERROR: convert to the result type given to match<R>(...)
#include <ptn/patternia.hpp>

struct Wrapper {
  explicit Wrapper(int v) : value(v) {
  }
  int value;
};

int main() {
  using namespace ptn;
  int value = 1;
  // An explicit constructor is not an implicit conversion.
  Wrapper w = match<Wrapper>(value) | on(_ >> 1);
  return w.value;
}
