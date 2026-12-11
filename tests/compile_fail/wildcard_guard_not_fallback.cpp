#include <ptn/patternia.hpp>

// _[cond] can reject a value, so it is not a fallback.
// EXPECT_ERROR: [Patternia.on]: missing fallback
int main() {
  using namespace ptn;
  int n = 1;
  return match(n) | on(_[_ > 0] >> 1);
}
