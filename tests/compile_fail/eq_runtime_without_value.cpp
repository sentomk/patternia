// EXPECT_ERROR: [Patternia.eq]: eq<> has no value to compare with
// EXPECT_ERROR: eq<>(x) >> handler
// FORBID_ERROR: missing fallback
// FORBID_ERROR: common_type
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn::unqualified;
  int value = 0;
  return ptn::match(value) | on(ptn::eq<> >> 1, _ >> 0);
}
