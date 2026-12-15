// none is already covered by the first case.
// EXPECT_ERROR: [Patternia.on]: redundant case
// EXPECT_ERROR: redundant_case<3>
#include <ptn/patternia.hpp>

#include <optional>

int main() {
  using namespace ptn::unqualified;
  std::optional<int> o;
  return ptn::match(o)
         | on(ptn::none >> 1, ptn::some >> 2, ptn::none >> 3);
}
