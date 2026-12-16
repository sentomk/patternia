#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.range]: range<L, H> and within<L, H> are half-open
int main() {
  using namespace ptn::unqualified;
  int n = 0;
  return ptn::match(n) | on<ptn::within<10, 0>>(_ >> 0);
}
