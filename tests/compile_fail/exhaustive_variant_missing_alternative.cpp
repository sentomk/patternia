#include <ptn/patternia.hpp>

#include <variant>

struct Circle {};
struct Square {};
struct Triangle {};

// A variant match without a fallback must cover every alternative.
// The diagnostic names the uncovered one, with its index.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: alternative<2
// FORBID_ERROR: alternative<0
// FORBID_ERROR: alternative<1
// FORBID_ERROR: missing fallback
int main() {
  using namespace ptn;
  std::variant<Circle, Square, Triangle> s = Circle{};
  return match(s) | on(is<Circle> >> 1, is<Square> >> 2);
}
