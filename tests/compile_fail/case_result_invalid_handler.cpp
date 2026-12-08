// EXPECT_ERROR: [Patternia.match] Handler signature does not match
// EXPECT_ERROR: the pattern's binding result.
// FORBID_ERROR: no matching function for call to
#include <ptn/patternia.hpp>
#include <string>

using namespace ptn;

struct StringHandler {
  int operator()(const std::string &) const {
    return 1;
  }
};

// Return-type deduction must diagnose an incompatible handler
// without relying on the validation statements in match(). MSVC
// instantiates it first.
using result = ptn::detail::core::traits::
    case_result_t<int &, decltype(_ >> StringHandler{})>;

int main() {
}
