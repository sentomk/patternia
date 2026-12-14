#include <ptn/patternia.hpp>

int main() {
  int  x = 1;
  auto r = ptn::match(x).when(ptn::eq<>(1) >> 1);
  (void) r;
  return 0;
}
