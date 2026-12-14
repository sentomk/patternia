// EXPECT_ERROR: [Patternia.eq]: eq<>() has neither a value nor a
// EXPECT_ERROR: eq<>(x) for a value known at run time
// FORBID_ERROR: missing fallback
// FORBID_ERROR: common_type
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn::unqualified;
  int value = 0;
  return ptn::match(value) | on(ptn::eq<>() >> 1, _ >> 0);
}
