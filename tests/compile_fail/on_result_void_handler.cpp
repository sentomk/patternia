// EXPECT_ERROR: [Patternia.match]: a handler's result does not
// EXPECT_ERROR: convert to the result type given to match<R>(...)
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn;
  int value = 1;
  // A void handler has no result to convert to a non-void R.
  return match<int>(value) | on(eq<>(1) >> 1, _ >> [] {});
}
