#include <ptn/patternia.hpp>

// 60 and [90, 101) are in the domain but in no case.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: value<60>
// EXPECT_ERROR: range<90,
int main() {
  using namespace ptn::unqualified;
  int score = 0;
  return ptn::match(score)
         | on<ptn::within<0, 101>>(ptn::range<0, 60> >> 0,
                                   ptn::range<61, 90> >> 1);
}
