// is<int> already matches every int, so is<int>(0) is dead.
// EXPECT_ERROR: [Patternia.on]: redundant case
// EXPECT_ERROR: redundant_case<2>
// FORBID_ERROR: missing fallback
// FORBID_ERROR: non-exhaustive match
#include <ptn/patternia.hpp>

#include <string>
#include <variant>

int main() {
  using namespace ptn::unqualified;
  std::variant<int, std::string> v = 1;
  return ptn::match(v)
         | on(ptn::is<int> >> 1, ptn::is<int>(0) >> 2, _ >> 3);
}
