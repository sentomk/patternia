// EXPECT_ERROR: [Patternia.on]: on<E> needs the enumerators of E
// FORBID_ERROR: missing fallback
#include <ptn/patternia.hpp>

enum class Wide : int {
  a,
  b
};

int main() {
  using namespace ptn::unqualified;
  return ptn::match(0) | on<Wide>(ptn::eq<Wide::a> >> 1, _ >> 2);
}
