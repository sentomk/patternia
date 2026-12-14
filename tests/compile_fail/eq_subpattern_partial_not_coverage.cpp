// eq<V>(p) covers V only when p matches every value.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: value<true>
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn::unqualified;
  bool flag = true;
  return ptn::match(flag)
         | on(ptn::eq<true>($[_ == true]) >> 1, ptn::eq<false> >> 0);
}
