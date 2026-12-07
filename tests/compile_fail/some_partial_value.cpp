#include <ptn/patternia.hpp>

// Both present cases can reject the contained value.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: some_factory
int main() {
  using namespace ptn;
  return match(std::optional<int>{})
         | on(none >> 0, some(1) >> 1, some($)[_ > 1] >> 2);
}
