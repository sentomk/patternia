// EXPECT_ERROR: [Patternia.match]: handler cannot accept the owned
#include <ptn/patternia.hpp>
#include <string>
#include <variant>

int main() {
  using namespace ptn;
  using V = std::variant<int, std::string>;
  // Owned is<int> narrows to int &&, not std::string.
  return match(V{1})
         | on(
             is<int> >> [](const std::string &) { return 1; },
             _ >> 0);
}
