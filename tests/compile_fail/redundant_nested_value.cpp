#include <ptn/patternia.hpp>

#include <variant>

// is<bool>(eq<true>) and is<bool>(eq<false>) cover every bool.
// EXPECT_ERROR: [Patternia.on]: redundant case
int main() {
  using namespace ptn;
  std::variant<bool, int> v = 1;
  return match(v)
         | on(is<bool>(eq<true>) >> 1,
              is<bool>(eq<false>) >> 2,
              is<bool> >> 3,
              is<int> >> 4);
}
