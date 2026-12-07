#include <ptn/patternia.hpp>

#include <variant>

// `$` before the last case does not complete the list: the cases
// after it can never be selected.
// EXPECT_ERROR: [Patternia.on]: missing fallback
// FORBID_ERROR: non-exhaustive match
int main() {
  using namespace ptn;
  std::variant<int, long> v = 1;
  return match(v) | on($ >> 1, is<int> >> 2);
}
