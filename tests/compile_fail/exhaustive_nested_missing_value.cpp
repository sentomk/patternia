#include <ptn/patternia.hpp>

#include <optional>

// No case covers a present false.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: some<
// EXPECT_ERROR: value<false>
// FORBID_ERROR: value<true>
int main() {
  using namespace ptn;
  std::optional<bool> o;
  return match(o) | on(some(eq<true>) >> 1, none >> 0);
}
