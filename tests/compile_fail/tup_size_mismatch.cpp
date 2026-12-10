#include <ptn/patternia.hpp>

#include <utility>

// One subpattern per element.
// EXPECT_ERROR: [Patternia.tup]: tup(...) takes exactly one
// FORBID_ERROR: needs a tuple-like
int main() {
  using namespace ptn;
  std::pair<int, int> p{1, 2};
  return match(p) | on(tup(0, _, _) >> 1, _ >> 0);
}
