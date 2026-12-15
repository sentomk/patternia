// EXPECT_ERROR: [Patternia.match]: a handler's result does not
// EXPECT_ERROR: convert to the result type given to match<R>(...)
// FORBID_ERROR: common_type
#include <ptn/patternia.hpp>
#include <string>

int main() {
  using namespace ptn;
  int value = 1;
  // The string case is never selected for this subject, but every
  // handler result must convert to R.
  return match<int>(value)
         | on(eq<>(1) >> 1, _ >> std::string("other"));
}
