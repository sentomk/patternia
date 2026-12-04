// EXPECT_ERROR: [Patternia.match] Handler signature does not match
// EXPECT_ERROR: the pattern's binding result.
// FORBID_ERROR: At least one case's handler
#include <ptn/patternia.hpp>
#include <string>
#include <variant>

int main() {
  using namespace ptn;
  std::variant<int, std::string> v = 1;
  // is<int> narrows to const int &, not std::string.
  return match(v)
         | on(
             is<int> >> [](const std::string &) { return 1; },
             _ >> 0);
}
