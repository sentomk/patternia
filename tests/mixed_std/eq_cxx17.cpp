// Built as C++17 and linked with a C++20 translation unit: eq is
// declared differently in the two, in different inline namespaces.
#include <ptn/patternia.hpp>

int eq_cxx17(int n) {
  using namespace ptn::unqualified;
  return ptn::match(n)
         | on(ptn::eq<1> >> 10, ptn::eq<>(2) >> 20, _ >> 0);
}
