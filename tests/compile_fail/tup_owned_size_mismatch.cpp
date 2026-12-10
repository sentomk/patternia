#include <ptn/patternia.hpp>

#include <utility>

// The same check for an owned subject, whose bindings are deduced on
// a separate path.
// EXPECT_ERROR: [Patternia.tup]: tup(...) takes exactly one
// FORBID_ERROR: needs a tuple-like
int main() {
  using namespace ptn;
  return match(std::pair<int, int>{1, 2}) | on(tup(0) >> 1, _ >> 0);
}
