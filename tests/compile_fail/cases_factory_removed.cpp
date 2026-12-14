#include <ptn/patternia.hpp>

int main() {
  auto pack = ptn::cases(ptn::eq<>(1) >> 1, ptn::_ >> 0);
  (void) pack;
  return 0;
}
