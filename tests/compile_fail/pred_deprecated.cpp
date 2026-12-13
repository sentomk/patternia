// pred is deprecated: using it must warn, and the warning must name
// the removal release and the replacement. The warning is turned
// into an error here so the compile-fail harness can check its text.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(error : 4996)
#else
#pragma GCC diagnostic error "-Wdeprecated-declarations"
#endif

#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.pred]: deprecated in v0.10,
// EXPECT_ERROR: removed in v1.0. Use _[f] instead
int main() {
  using namespace ptn;
  int n = 2;
  return match(n)
         | on(pred([](int v) { return v % 2 == 0; }) >> 1, _ >> 0);
}
