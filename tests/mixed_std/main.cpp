// Built as C++20 together with eq_cxx17.cpp built as C++17. The
// program links and each translation unit sees its own eq.
#include <ptn/patternia.hpp>

#include <string_view>

int eq_cxx17(int n);

namespace {
  int eq_cxx20(int n) {
    using namespace ptn::unqualified;
    return ptn::match(n)
           | on(ptn::eq<1> >> 100, ptn::eq<>(2) >> 200, _ >> 0);
  }

  int text(std::string_view s) {
    using namespace ptn::unqualified;
    return ptn::match(s) | on(ptn::eq<"go"> >> 1, _ >> 0);
  }
} // namespace

int main() {
  bool ok = eq_cxx17(1) == 10 && eq_cxx17(2) == 20
            && eq_cxx20(1) == 100 && eq_cxx20(2) == 200
            && text("go") == 1 && text("no") == 0;
  return ok ? 0 : 1;
}
