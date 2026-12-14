// lit(x) was replaced by eq<>(x) and removed before v1.0.
#include <ptn/patternia.hpp>

int main() {
  auto v = ptn::lit(1);
  (void) v;
  return 0;
}
