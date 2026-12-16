#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.range]: range<L, H> matches an integer subject
int main() {
  using namespace ptn::unqualified;
  double d = 0;
  return ptn::match(d) | on(ptn::range<0, 10> >> 1, _ >> 0);
}
