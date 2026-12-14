#include <ptn/patternia.hpp>

// A bool match without a fallback needs eq<true> and eq<false>.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: value<false>
// FORBID_ERROR: value<true>
int main() {
  using namespace ptn;
  bool b = true;
  return match(b) | on(eq<true> >> 1);
}
