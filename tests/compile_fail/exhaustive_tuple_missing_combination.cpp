#include <ptn/patternia.hpp>

// Neither case covers (false, false).
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: tup<
// EXPECT_ERROR: value<false>
// FORBID_ERROR: value<true>
int main() {
  using namespace ptn::unqualified;
  bool a = false;
  bool b = false;
  return ptn::match(a, b)
         | on(ptn::tup(ptn::eq<true>, _) >> 1,
              ptn::tup(_, ptn::eq<true>) >> 2);
}
