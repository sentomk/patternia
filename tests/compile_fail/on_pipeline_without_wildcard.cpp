#include <ptn/patternia.hpp>

using namespace ptn;

int main() {
  int  x = 1;
  auto r = match(x) | on(eq<>(1) >> 1, eq<>(2) >> 2);
  (void) r;
  return 0;
}
