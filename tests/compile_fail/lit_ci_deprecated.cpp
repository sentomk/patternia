// lit_ci is deprecated: using it must warn, and the warning must
// name the removal release and the replacement. The warning is
// turned into an error here so the compile-fail harness can check
// its text.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(error : 4996)
#else
#pragma GCC diagnostic error "-Wdeprecated-declarations"
#endif

#include <ptn/patternia.hpp>

#include <string>

// EXPECT_ERROR: [Patternia.lit_ci]: deprecated in v0.10,
// EXPECT_ERROR: removed in v1.0. Use pred with your own comparison
int main() {
  std::string s = "Hello";
  return ptn::match(s)
         | ptn::on(ptn::lit_ci("hello") >> 1, ptn::_ >> 0);
}
