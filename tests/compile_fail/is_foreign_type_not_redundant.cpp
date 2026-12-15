// is<double> names no alternative: its own error, not a redundant
// case.
// EXPECT_ERROR: [Patternia.is]: Alternative type not found
// FORBID_ERROR: redundant case
#include <ptn/patternia.hpp>

#include <string>
#include <variant>

int main() {
  using namespace ptn::unqualified;
  std::variant<int, std::string> v = 1;
  return ptn::match(v) | on(ptn::is<double> >> 1, _ >> 2);
}
