#include <ptn/patternia.hpp>

#include <limits>

// Naming [LLONG_MIN, 0) does not overflow.
// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: range<
// FORBID_ERROR: outside the range of representable values
// FORBID_ERROR: is not a constant expression
int main() {
  using namespace ptn::unqualified;
  using limits = std::numeric_limits<long long>;
  long long n  = 0;
  return ptn::match(n)
         | on<ptn::within<limits::min(), limits::max()>>(
             ptn::eq<0LL> >> 0);
}
