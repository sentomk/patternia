// EXPECT_ERROR: [Patternia.match] Handler signature does not
#include <ptn/patternia.hpp>
#include <memory>
#include <variant>

int main() {
  using namespace ptn;
  std::variant<std::unique_ptr<int>, int> v = std::make_unique<int>(
      1);
  // A borrowed variant narrows to const std::unique_ptr<int> &,
  // which cannot move into a by-value parameter.
  return match(v)
         | on(
             is<std::unique_ptr<int>> >>
                 [](std::unique_ptr<int> p) { return *p; },
             _ >> 0);
}
