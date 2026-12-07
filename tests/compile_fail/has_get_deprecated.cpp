#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(error : 4996)
#else
#pragma GCC diagnostic error "-Wdeprecated-declarations"
#endif

#include <ptn/patternia.hpp>

struct Point {
  int x;
  int y;
};

// EXPECT_ERROR: [Patternia.has.get]: deprecated in v0.10,
// EXPECT_ERROR: removed in v1.0. Use member subpatterns instead
// EXPECT_ERROR: has<&Point::x, &Point::y>($, $)
int main() {
  auto [x, y] = ptn::has<&Point::x, &Point::y>;
}
