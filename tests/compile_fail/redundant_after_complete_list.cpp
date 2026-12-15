// The first three cases cover every alternative; the fourth is dead.
// EXPECT_ERROR: [Patternia.on]: redundant case
// EXPECT_ERROR: redundant_case<4>
#include <ptn/patternia.hpp>

#include <string>
#include <variant>

int main() {
  using namespace ptn::unqualified;
  std::variant<int, std::string, double> v = 1;
  return ptn::match(v)
         | on(ptn::is<int> >> 1,
              ptn::is<std::string> >> 2,
              ptn::is<double> >> 3,
              ptn::any(ptn::is<int>, ptn::is<double>) >> 4);
}
