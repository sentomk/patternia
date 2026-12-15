// EXPECT_ERROR: [Patternia.match]: a handler's result does not
// EXPECT_ERROR: convert to the result type given to match<R>(...)
// FORBID_ERROR: common_type
#include <ptn/patternia.hpp>
#include <memory>

int main() {
  using namespace ptn;
  // Owned subject: results are checked against the owned bindings.
  auto result = match<int>(std::make_unique<int>(1))
                | on($ >> [](std::unique_ptr<int> p) { return p; });
  return result;
}
