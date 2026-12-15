// EXPECT_ERROR: [Patternia.match]: a handler's result does not
// EXPECT_ERROR: A reference R must bind directly to a reference the
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn;
  int value  = 1;
  int stored = 2;
  // `const long &` would bind to a temporary converted from the
  // handler's `int &`, which dangles once the match returns.
  const long &result = match<const long &>(value)
                       | on(_ >> [&]() -> int & { return stored; });
  return static_cast<int>(result);
}
