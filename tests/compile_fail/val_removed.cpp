// val<V> was replaced by eq<V> and removed before v1.0.
#include <ptn/patternia.hpp>

int main() {
  auto v = ptn::val<1>;
  (void) v;
  return 0;
}
