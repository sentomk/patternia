#include <ptn/patternia.hpp>

// The first two cases cover every combination the third matches.
// EXPECT_ERROR: [Patternia.on]: redundant case
int main() {
  using namespace ptn::unqualified;
  bool a = false;
  int  n = 0;
  return ptn::match(a, n)
         | on(
             ptn::tup(ptn::eq<true>, _) >> 1,
             ptn::tup(ptn::eq<false>, $) >> [](int x) { return x; },
             ptn::tup(ptn::eq<false>, 0) >> 2,
             _ >> 3);
}
