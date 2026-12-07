#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.some/none]: expected std::optional
int main() {
  using namespace ptn;
  return match(1) | on(none >> 1, _ >> 0);
}
