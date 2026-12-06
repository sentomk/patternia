// The range mode tags are deprecated together with rng: naming one
// must warn on its own, so code that keeps a tag in a variable is
// reported too.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(error : 4996)
#else
#pragma GCC diagnostic error "-Wdeprecated-declarations"
#endif

#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.rng]: range mode tags are deprecated
// EXPECT_ERROR: removed in v1.0, together with rng
int main() {
  auto mode = ptn::pat::mod::open;
  (void) mode;
  return 0;
}
