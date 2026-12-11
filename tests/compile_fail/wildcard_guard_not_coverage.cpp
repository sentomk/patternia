#include <ptn/patternia.hpp>

#include <variant>

// A guard never counts as coverage, even one that always holds.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: alternative<1
int main() {
  using namespace ptn;
  std::variant<int, long> v = 1;
  return match(v)
         | on(is<int> >> 1,
              _[([](const auto &) { return true; })] >> 2);
}
