#include <ptn/patternia.hpp>

#include <utility>
#include <variant>

// tup(...) with a literal element does not cover its alternative.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: alternative<1
int main() {
  using namespace ptn;
  std::variant<int, std::pair<int, int>> v = 1;
  return match(v)
         | on(is<int> >> 0, is<std::pair<int, int>>(tup(0, _)) >> 1);
}
