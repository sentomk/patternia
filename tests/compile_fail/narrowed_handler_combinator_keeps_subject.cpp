// EXPECT_ERROR: [Patternia.match] Handler signature does not
#include <ptn/patternia.hpp>
#include <string>
#include <variant>

int main() {
  using namespace ptn;
  std::variant<int, double, std::string> v = 1;
  // A combinator passes the whole variant subject, not an
  // alternative.
  return match(v)
         | on(
             any(is<int>, is<double>) >> [](int x) { return x; },
             _ >> 0);
}
