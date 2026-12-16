#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <optional>
#include <tuple>

TEST(PublicApi, FullyQualifiedPipelineOnWorksWithoutUsingDirective) {
  int x = 1;

  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(1) >> 42, ptn::_ >> 0);

  EXPECT_EQ(result, 42);
}

TEST(PublicApi,
     FullyQualifiedPipelinePtnOnWorksWithoutUsingDirective) {
  int x = 2;

  int result = ptn::match(x)
               | PTN_ON(
                   ptn::eq<1> >> 1, ptn::eq<2> >> 2, ptn::_ >> 0);

  EXPECT_EQ(result, 2);
}

namespace {
  namespace application {
    namespace core {
      inline constexpr int empty = -1;
    }
    namespace meta {
      using payload = int;
    }
  } // namespace application
} // namespace

TEST(PublicApi, UsingDirectiveLeavesCoreAndMetaToTheApplication) {
  using namespace application;
  using namespace ptn;

  std::optional<meta::payload> value{42};
  auto                         cases = on(
      some(bnd) >> [](int n) { return n; }, none >> core::empty);
  EXPECT_EQ(match(value) | cases, 42);
  value.reset();
  EXPECT_EQ(match(value) | cases, -1);
}

namespace {
  struct Record {
    int field;
  };

  struct Field : ptn::detail::pat::base::pattern_base<Field> {
    constexpr bool match(const Record &) const noexcept {
      return true;
    }
    constexpr std::tuple<> bind(const Record &) const noexcept {
      return {};
    }
  };
} // namespace

namespace ptn::detail::pat::base {
  template <>
  struct narrowed_subject<Field, const Record &> {
    using type = const int &;

    static constexpr type get(const Record &record) noexcept {
      return record.field;
    }
  };
} // namespace ptn::detail::pat::base

TEST(PublicApi, SomeHonorsCustomNarrowingOfItsSubpattern) {
  std::optional<Record> record{Record{42}};
  auto                  cases = ptn::on(
      ptn::some(Field{}) >> [](int n) { return n; }, ptn::_ >> -1);
  EXPECT_EQ(ptn::match(record) | cases, 42);
}
