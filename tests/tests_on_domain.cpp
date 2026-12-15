#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <cstdint>
#include <stdexcept>

using namespace ptn::unqualified;

namespace {
  enum class Status : std::uint8_t {
    Ok     = 0,
    Retry  = 10,
    Failed = 100
  };

  // A value of Status that is no enumerator, on purpose.
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  constexpr Status not_an_enumerator = static_cast<Status>(3);

  int classify(long code) {
    return ptn::match(code)
           | on<Status>(ptn::eq<Status::Ok> >> 1,
                        ptn::eq<Status::Retry> >> 2,
                        ptn::eq<Status::Failed> >> 3);
  }
} // namespace

TEST(OnDomain, IntegersMatchAsEnumerators) {
  EXPECT_EQ(classify(0), 1);
  EXPECT_EQ(classify(10), 2);
  EXPECT_EQ(classify(100), 3);
  auto same = ptn::match(10) | on<Status>($ >> [](Status s) {
                return s == Status::Retry;
              });
  EXPECT_TRUE(same);
}

TEST(OnDomain, ValuesOutsideTheDomainThrow) {
  EXPECT_THROW(classify(7), ptn::bad_domain);
  EXPECT_THROW(classify(266), ptn::bad_domain); // would wrap to 10
  EXPECT_THROW(classify(-246), ptn::bad_domain);
  // `_` covers the domain, not a value outside it.
  auto with_fallback = [](int code) {
    return ptn::match(code)
           | on<Status>(ptn::eq<Status::Ok> >> 1, _ >> 9);
  };
  EXPECT_EQ(with_fallback(10), 9);
  EXPECT_THROW(with_fallback(7), std::out_of_range);
  EXPECT_THROW(ptn::match(not_an_enumerator)
                   | on<Status>(ptn::eq<Status::Ok> >> 1, _ >> 2),
               ptn::bad_domain);
}

TEST(OnDomain, CompleteEnumMatchThrowsForNonEnumerator) {
  auto name = [](Status s) {
    return ptn::match(s)
           | on(ptn::eq<Status::Ok> >> 1,
                ptn::eq<Status::Retry> >> 2,
                ptn::eq<Status::Failed> >> 3);
  };
  EXPECT_EQ(name(Status::Failed), 3);
  EXPECT_THROW(name(not_an_enumerator), ptn::bad_domain);
}

TEST(OnDomain, ExplicitResultAndOwnedSubject) {
  auto r = ptn::match<long>(std::uint8_t{100})
           | on<Status>(ptn::eq<Status::Failed> >> 5, _ >> 0);
  static_assert(std::is_same_v<decltype(r), long>);
  EXPECT_EQ(r, 5L);
}
