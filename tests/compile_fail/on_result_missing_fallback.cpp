// EXPECT_ERROR: [Patternia.on]: missing fallback
// FORBID_ERROR: does not convert to the result type
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn;
  int value = 1;
  // match<R> fixes the result type only; it does not supply a
  // fallback.
  return match<int>(value) | on(eq<>(1) >> 1);
}
