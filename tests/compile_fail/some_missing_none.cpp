#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: none_pattern
int main() {
  using namespace ptn;
  return match(std::optional<int>{}) | on(some >> 1);
}
