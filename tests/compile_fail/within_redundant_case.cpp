#include <ptn/patternia.hpp>

// range<0, 6> already matched every value of range<3, 5>.
// EXPECT_ERROR: [Patternia.on]: redundant case
int main() {
  using namespace ptn::unqualified;
  int n = 0;
  return ptn::match(n)
         | on<ptn::within<0, 10>>(
             ptn::range<0, 6> >> 0, ptn::range<3, 5> >> 1, _ >> 2);
}
