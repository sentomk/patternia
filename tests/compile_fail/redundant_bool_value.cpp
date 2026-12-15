// The second eq<true> repeats the first.
// EXPECT_ERROR: [Patternia.on]: redundant case
// EXPECT_ERROR: redundant_case<2>
// FORBID_ERROR: missing fallback
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn::unqualified;
  bool flag = true;
  return ptn::match(flag)
         | on(ptn::eq<true> >> 1, ptn::eq<true> >> 2, _ >> 3);
}
