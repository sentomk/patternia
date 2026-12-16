#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.range]: range<L, H> is half-open
int main() {
  using namespace ptn::unqualified;
  int n = 0;
  return ptn::match(n) | on(ptn::range<10, 0> >> 1, _ >> 0);
}
