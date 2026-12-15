// match(subject, cases...) was removed; with several subjects, a
// case is still not taken for one.
// EXPECT_ERROR: [Patternia.match]: a case is not a subject
// EXPECT_ERROR: match(subject) | on(cases...)
#include <ptn/patternia.hpp>

int main() {
  int  x = 1;
  auto r = ptn::match(x, ptn::eq<>(1) >> 1, ptn::_ >> 0);
  (void) r;
  return 0;
}
