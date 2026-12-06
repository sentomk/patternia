// rng is deprecated: using it must warn, and the warning must name
// the removal release and the guard expression to write instead. The
// warning is turned into an error here so the compile-fail harness
// can check its text.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(error : 4996)
#else
#pragma GCC diagnostic error "-Wdeprecated-declarations"
#endif

#include <ptn/patternia.hpp>

// EXPECT_ERROR: [Patternia.rng]: deprecated in v0.10,
// EXPECT_ERROR: removed in v1.0. Use a guard expression
// EXPECT_ERROR: $[_ >= lo && _ <= hi]
int main() {
  int x = 5;
  return ptn::match(x)
         | ptn::on(ptn::$[ptn::rng(0, 10)] >> 1, ptn::_ >> 0);
}
