#include <ptn/patternia.hpp>

#include <variant>

// A guarded case can reject its alternative at run time, so it does
// not count as coverage.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: alternative<1
int main() {
  using namespace ptn;
  std::variant<int, long> v = 1;
  return match(v) | on(is<int> >> 1, $(is<long>)[_ > 0] >> 2);
}
