#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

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

namespace {
  constexpr const char *grade(int score) {
    return ptn::match(score)
           | on<ptn::within<0, 101>>(ptn::range<0, 60> >> "retry",
                                     ptn::range<60, 101> >> "pass");
  }

  constexpr int third(unsigned n) {
    return ptn::match(n % 3U)
           | on<ptn::within<0U, 3U>>(
               ptn::eq<0U> >> 0, ptn::eq<1U> >> 1, ptn::eq<2U> >> 2);
  }
} // namespace

TEST(OnDomain, IntervalsCoverAWithinDomain) {
  static_assert(grade(59)[0] == 'r' && grade(60)[0] == 'p');
  static_assert(third(5) == 2);
  EXPECT_STREQ(grade(100), "pass");
  // Literals, ranges and their unions, on a subject of another type.
  auto size = [](std::uint8_t b) {
    return ptn::match(b)
           | on<ptn::within<0, 10>>(
               ptn::eq<0> >> 0,
               ptn::range<1, 5> >> 1,
               (ptn::eq<5> || ptn::range<6, 10>) >> 2);
  };
  EXPECT_EQ(size(0), 0);
  EXPECT_EQ(size(4), 1);
  EXPECT_EQ(size(9), 2);
}

TEST(OnDomain, ValuesOutsideTheIntervalThrow) {
  EXPECT_THROW(grade(101), ptn::bad_domain);
  EXPECT_THROW(grade(-1), ptn::bad_domain);
  // Compared by value: neither wraps into [0, 101).
  auto wide = [](long long v) {
    return ptn::match(v)
           | on<ptn::within<0, 101>>(ptn::range<0, 101> >> 1);
  };
  EXPECT_EQ(wide(50), 1);
  EXPECT_THROW(wide(4294967296LL + 50), ptn::bad_domain);
  auto narrow = [](unsigned v) {
    return ptn::match(v) | on<ptn::within<-5, 5>>(_ >> 1);
  };
  EXPECT_EQ(narrow(4U), 1);
  EXPECT_THROW(narrow(4294967295U), ptn::bad_domain);
  // `_` covers the domain, not a value outside it.
  auto with_fallback = [](int v) {
    return ptn::match(v)
           | on<ptn::within<0, 3>>(ptn::eq<0> >> 0, _ >> 1);
  };
  EXPECT_EQ(with_fallback(2), 1);
  EXPECT_THROW(with_fallback(7), std::out_of_range);
}

TEST(OnDomain, WithinExtremeBoundsAndOwnedSubject) {
  using limits = std::numeric_limits<long long>;
  auto sign    = [](long long v) {
    return ptn::match(v)
           | on<ptn::within<limits::min(), limits::max()>>(
               ptn::range<limits::min(), 0LL> >> -1,
               ptn::eq<0LL> >> 0,
               ptn::range<1LL, limits::max()> >> 1);
  };
  EXPECT_EQ(sign(limits::min()), -1);
  EXPECT_EQ(sign(limits::max() - 1), 1);
  EXPECT_THROW(sign(limits::max()), ptn::bad_domain);

  auto r = ptn::match<long>(std::int8_t{-3})
           | on<ptn::within<-5, 5>>(ptn::range<-5, 0> >> 1,
                                    $(ptn::range<0, 5>) >> 2);
  static_assert(std::is_same_v<decltype(r), long>);
  EXPECT_EQ(r, 1L);
}
