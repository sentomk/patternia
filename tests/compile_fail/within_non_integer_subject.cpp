#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.on]: on<within<L, H>> takes an integer subject
int main() {
  using namespace ptn::unqualified;
  double d = 0;
  return ptn::match(d) | on<ptn::within<0, 10>>(_ >> 0);
}
