// lit_ci is deprecated in v0.10 and removed in v1.0. Its tests stay
// until removal; this file alone is built without the deprecation
// warning (see tests/CMakeLists.txt), and
// compile_fail/lit_ci_deprecated.cpp checks that the warning fires.

#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <string>
#include <string_view>

using namespace ptn;

TEST(LitCiDeprecated, LitCiMatchesAsciiCaseInsensitive) {
  std::string s      = "HeLLo";
  int         result = ptn::match(s)
               | ptn::on(ptn::lit_ci("hello") >> 1, ptn::_ >> 0);

  EXPECT_EQ(result, 1);
}

// --- lit_ci branch coverage: non-letter chars, size mismatch,
// and the generic convertible-to-string_view comparison path. ---

TEST(LitCiDeprecated, LitCiNonLetterCharacters) {
  // Exercises tolower_ascii's non-letter branch (digits/symbols).
  std::string s = "ABC-123_XYZ";
  auto        r = ptn::match(s)
           | ptn::on(ptn::lit_ci("abc-123_xyz") >> 1, ptn::_ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(LitCiDeprecated, LitCiSizeMismatch) {
  // Different lengths hit the early-return false in iequal_ascii.
  std::string s = "ab";
  auto        r = ptn::match(s)
           | ptn::on(ptn::lit_ci("abc") >> 1, ptn::_ >> 0);
  EXPECT_EQ(r, 0);
}

TEST(LitCiDeprecated, LitCiAgainstStringViewSubject) {
  // Subject as std::string_view exercises the comparison through
  // the string_view overload.
  std::string_view s = "HeLLo";
  auto             r = ptn::match(s)
           | ptn::on(ptn::lit_ci("hello") >> 1, ptn::_ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(LitCiDeprecated, LitCiCharLiteralSubject) {
  // const char* subject forces the templated convertible overload
  // of iequal_ascii::operator().
  const char *s = "World";
  auto        r = ptn::match(s)
           | ptn::on(ptn::lit_ci("WORLD") >> 1, ptn::_ >> 0);
  EXPECT_EQ(r, 1);
}

TEST(LitCiDeprecated, LitCiRejectsSameLengthMismatch) {
  for (std::string value : {"xBC", "AxC", "ABx"}) {
    EXPECT_EQ(match(value) | on(lit_ci("abc") >> 1, _ >> 0), 0);
  }
}

TEST(LitCiDeprecated, AnyWithLitCi) {
  std::string s      = "HeLLo";
  int         result = match(s)
               | on(any(lit_ci("hello"), lit_ci("world")) >> 1,
                    _ >> 0);

  EXPECT_EQ(result, 1);
}
