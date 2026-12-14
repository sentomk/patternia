#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <type_traits>

// No using-directive for `ptn` here: every name used without a
// prefix must come from ptn::unqualified.

namespace lex {
  struct Token {
    int kind;
  };

  // A user function with the same name as ptn::match. An unqualified
  // match(t) on a const Token would call it.
  constexpr bool match(const Token &t) {
    return t.kind == 1;
  }
} // namespace lex

TEST(Unqualified, ImportsTheCaseSyntax) {
  using namespace ptn::unqualified;
  auto sign = [](int n) {
    return ptn::match(n)
           | on(
               ptn::val<0> >> 0,
               $[_ > 0] >> [](int v) { return v; },
               _ >> -1);
  };
  EXPECT_EQ(sign(0), 0);
  EXPECT_EQ(sign(5), 5);
  EXPECT_EQ(sign(-5), -1);

  auto widened = ptn::match(3)
                 | on<long>(bnd >> [](int v) { return v; });
  static_assert(std::is_same_v<decltype(widened), long>);
  EXPECT_EQ(widened, 3L);
}

TEST(Unqualified, NamesTheSameEntities) {
  static_assert(&ptn::unqualified::_ == &ptn::_);
  static_assert(&ptn::unqualified::bnd == &ptn::bnd);
#ifndef PTN_NO_DOLLAR
  static_assert(&ptn::unqualified::$ == &ptn::$);
#endif
}

TEST(Unqualified, LeavesCommonNamesFree) {
  using namespace ptn::unqualified;
  // Pattern names are not imported, so locals may use them.
  int match = 2;
  int val   = 1;
  int is    = 0;
  int tup   = 3;
  int r     = ptn::match(match)
          | on(ptn::val<1> >> val, ptn::val<2> >> tup, _ >> is);
  EXPECT_EQ(r, 3);
}

TEST(Unqualified, QualifiedMatchIgnoresUserMatchFunctions) {
  using namespace ptn::unqualified;
  const lex::Token token{1};
  EXPECT_TRUE(match(token)); // found by argument-dependent lookup
  auto kind = ptn::match(token)
              | on(_ >> [](const lex::Token &t) { return t.kind; });
  EXPECT_EQ(kind, 1);
}
