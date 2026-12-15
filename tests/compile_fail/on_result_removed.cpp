// on<long>: on<D> takes an enumeration, and on<R> no longer sets the
// result type. The error points to match<R>, and the cases still
// form a valid match, so nothing else is reported.
// EXPECT_ERROR: on<R> no longer sets the result type
// EXPECT_ERROR: ptn::match<R>(subject) | on(...)
// FORBID_ERROR: missing fallback
// FORBID_ERROR: no matching function
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn::unqualified;
  int  value = 1;
  long r     = ptn::match(value) | on<long>(_ >> 1);
  return static_cast<int>(r);
}
