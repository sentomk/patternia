#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

using namespace ptn;

namespace {
  template <std::size_t... I>
  auto sparse_dense_cases(std::index_sequence<I...>) {
    return on((eq<static_cast<int>(I * 4) - 256> >> static_cast<int>(
                   I + 1))...,
              _ >> -1);
  }

  int literal_handler() {
    return 7;
  }
} // namespace

TEST(LiteralPattern, DenseDispatchCoversFullSpanAndGaps) {
  // Cross every 16-slot dispatch block, including negative keys.
  auto cases = sparse_dense_cases(std::make_index_sequence<128>{});
  using plan = ptn::detail::core::common::detail::
      dispatch_plan<int, decltype(cases)::tuple_type>;
  static_assert(plan::kind
                == ptn::detail::core::common::detail::
                    dispatch_plan_kind::static_literal_dense);

  for (int value = -258; value <= 254; ++value) {
    const int offset   = value + 256;
    const int expected = offset >= 0 && offset <= 508
                                 && offset % 4 == 0
                             ? offset / 4 + 1
                             : -1;
    EXPECT_EQ(match(value) | cases, expected) << value;
  }
}

namespace {
  // A span more than four but at most eight times the number of
  // constant literals selects the runtime dense plan (#206).
  auto runtime_dense_cases() {
    return on(
        eq<0> >> 0, eq<1> >> 1, eq<2> >> 2, eq<20> >> 3, _ >> -1);
  }

  int brainfuck(char c) {
    return match(c)
           | on(eq<'+'> >> 0,
                eq<'-'> >> 1,
                eq<'>'> >> 2,
                eq<'<'> >> 3,
                eq<'.'> >> 4,
                eq<','> >> 5,
                eq<'['> >> 6,
                eq<']'> >> 7,
                _ >> -1);
  }
} // namespace

TEST(LiteralPattern, RuntimeDensePlanWithConstantLiterals) {
  namespace detail = ptn::detail::core::common::detail;
  auto cases       = runtime_dense_cases();
  using plan       = detail::dispatch_plan<int,
                                           decltype(cases)::tuple_type>;
  static_assert(
      plan::kind
      == detail::dispatch_plan_kind::literal_runtime_dense);

  for (int value = -3; value <= 24; ++value) {
    const int expected = value >= 0 && value <= 2 ? value
                         : value == 20            ? 3
                                                  : -1;
    EXPECT_EQ(match(value) | cases, expected) << value;
    EXPECT_EQ(match(int{value}) | cases, expected) << value; // owned
  }
  EXPECT_EQ(match(std::numeric_limits<int>::min()) | cases, -1);

  const std::string program = "+-><.,[]a";
  for (std::size_t i = 0; i < program.size(); ++i) {
    EXPECT_EQ(brainfuck(program[i]),
              i < 8 ? static_cast<int>(i) : -1);
  }
}

TEST(LiteralPattern, ExplicitLiteralSupportsBuiltinHandlers) {
  auto values    = on(eq<>(0) >> 1, _ >> (1 << 2));
  auto functions = on(eq<>(0) >> &literal_handler, _ >> 0);
  int  zero      = 0;
  int  other     = 1;
  EXPECT_EQ(match(zero) | values, 1);
  EXPECT_EQ(match(other) | values, 4);
  EXPECT_EQ(match(zero) | functions, 7);
  EXPECT_EQ(match(other) | functions, 0);
}

TEST(LiteralPattern, RuntimeEqMatchesExpectedValue) {
  int x      = 5;
  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(5) >> 42, ptn::_ >> -1);

  EXPECT_EQ(result, 42);
}

TEST(LiteralPattern, RuntimeEqOtherwiseFallback) {
  int x      = 3;
  int result = ptn::match(x)
               | ptn::on(ptn::eq<>(5) >> 42, ptn::_ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(LiteralPattern, RuntimeEqMatchesStringLiteral) {
  std::string s      = "hello";
  int         result = ptn::match(s)
               | ptn::on(ptn::eq<>("hello") >> 1, ptn::_ >> 0);

  EXPECT_EQ(result, 1);
}

TEST(LiteralPattern, RuntimeEqStringOtherwiseFallback) {
  std::string s      = "world";
  int         result = ptn::match(s)
               | ptn::on(ptn::eq<>("hello") >> 1, ptn::_ >> 0);

  EXPECT_EQ(result, 0);
}

TEST(LiteralPattern, EqMatchesCompileTimeValue) {
  int x      = 5;
  int result = ptn::match(x)
               | ptn::on(ptn::eq<5> >> 42, ptn::_ >> -1);

  EXPECT_EQ(result, 42);
}

TEST(LiteralPattern, EqCompileTimeOtherwiseFallback) {
  int x      = 3;
  int result = ptn::match(x)
               | ptn::on(ptn::eq<5> >> 42, ptn::_ >> -1);

  EXPECT_EQ(result, -1);
}

TEST(LiteralPattern, EqSelectsSparseDenseCases) {
  auto cases = on(
      ptn::eq<1> >> 1, ptn::eq<2> >> 2, ptn::eq<10> >> 10, _ >> 0);

  int one   = 1;
  int two   = 2;
  int ten   = 10;
  int other = 7;

  EXPECT_EQ(ptn::match(one) | cases, 1);
  EXPECT_EQ(ptn::match(two) | cases, 2);
  EXPECT_EQ(ptn::match(ten) | cases, 10);
  EXPECT_EQ(ptn::match(other) | cases, 0);
}

TEST(LiteralPattern, EqInlineOnSelectsDenseCases) {
  int one   = 1;
  int ten   = 10;
  int other = 7;

  int one_result = ptn::match(one)
                   | on(ptn::eq<1> >> 1,
                        ptn::eq<2> >> 2,
                        ptn::eq<10> >> 10,
                        _ >> 0);
  int ten_result = ptn::match(ten)
                   | on(ptn::eq<1> >> 1,
                        ptn::eq<2> >> 2,
                        ptn::eq<10> >> 10,
                        _ >> 0);
  int other_result = ptn::match(other)
                     | on(ptn::eq<1> >> 1,
                          ptn::eq<2> >> 2,
                          ptn::eq<10> >> 10,
                          _ >> 0);

  EXPECT_EQ(one_result, 1);
  EXPECT_EQ(ten_result, 10);
  EXPECT_EQ(other_result, 0);
}

TEST(LiteralPattern, EqStaticOnFactorySelectsDenseCases) {
  int one   = 1;
  int ten   = 10;
  int other = 7;

  int one_result   = ptn::match(one) | ptn::static_on([] {
                     return on(ptn::eq<1> >> 1,
                               ptn::eq<2> >> 2,
                               ptn::eq<10> >> 10,
                               _ >> 0);
                   });
  int ten_result   = ptn::match(ten) | ptn::static_on([] {
                     return on(ptn::eq<1> >> 1,
                               ptn::eq<2> >> 2,
                               ptn::eq<10> >> 10,
                               _ >> 0);
                   });
  int other_result = ptn::match(other) | ptn::static_on([] {
                       return on(ptn::eq<1> >> 1,
                                 ptn::eq<2> >> 2,
                                 ptn::eq<10> >> 10,
                                 _ >> 0);
                     });

  EXPECT_EQ(one_result, 1);
  EXPECT_EQ(ten_result, 10);
  EXPECT_EQ(other_result, 0);
}

TEST(LiteralPattern, EqPtnOnMacroSelectsDenseCases) {
  int one   = 1;
  int ten   = 10;
  int other = 7;

  int one_result = ptn::match(one)
                   | PTN_ON(ptn::eq<1> >> 1,
                            ptn::eq<2> >> 2,
                            ptn::eq<10> >> 10,
                            _ >> 0);
  int ten_result = ptn::match(ten)
                   | PTN_ON(ptn::eq<1> >> 1,
                            ptn::eq<2> >> 2,
                            ptn::eq<10> >> 10,
                            _ >> 0);
  int other_result = ptn::match(other)
                     | PTN_ON(ptn::eq<1> >> 1,
                              ptn::eq<2> >> 2,
                              ptn::eq<10> >> 10,
                              _ >> 0);

  EXPECT_EQ(one_result, 1);
  EXPECT_EQ(ten_result, 10);
  EXPECT_EQ(other_result, 0);
}

namespace {
  enum class Op : unsigned char {
    Add,
    Sub,
    Mul,
    Div
  };

  // Static literal cases dispatch through a keyed switch; these
  // matches must still be usable in constant expressions.
  constexpr int dense_literals(int x) {
    return match(x)
           | on(eq<1> >> 10, eq<2> >> 20, eq<3> >> 30, _ >> 0);
  }

  constexpr int sparse_literals(int x) {
    return match(x)
           | on(eq<-5> >> 1, eq<0> >> 2, eq<7> >> 3, _ >> 0);
  }

  constexpr int owned_literals(int x) {
    return match(static_cast<int &&>(x))
           | on(eq<1> >> 10, eq<2> >> 20, _ >> -1);
  }

  constexpr int enum_literals(Op op) {
    return match(op)
           | on(eq<Op::Add> >> 1,
                eq<Op::Sub> >> 2,
                eq<Op::Mul> >> 3,
                eq<Op::Div> >> 4,
                _ >> 0);
  }

  constexpr bool flip(bool b) {
    return match(b) | on(eq<true> >> false, eq<false> >> true);
  }
} // namespace

TEST(LiteralPattern, StaticLiteralMatchesAreConstantExpressions) {
  static_assert(dense_literals(2) == 20);
  static_assert(dense_literals(9) == 0);
  static_assert(sparse_literals(-5) == 1);
  static_assert(sparse_literals(6) == 0);
  static_assert(owned_literals(1) == 10);
  static_assert(owned_literals(5) == -1);
  static_assert(enum_literals(Op::Mul) == 3);
  static_assert(!flip(true));
  EXPECT_EQ(dense_literals(3), 30);
}

// Floating-point template arguments need compiler support beyond
// C++20 mode: Clang 16 rejects them, and Clang does not report full
// support in __cpp_nontype_template_args even where it has it.
#if defined(__cpp_nontype_template_args)                            \
    && __cpp_nontype_template_args >= 201911L
TEST(LiteralPattern, EqSupportsFloatingPointInCpp20) {
  double x   = 3.25;
  int    hit = ptn::match(x)
            | ptn::on(ptn::eq<3.25> >> 7, ptn::_ >> -1);

  EXPECT_EQ(hit, 7);
}
#endif

TEST(LiteralPattern,
     DenseIndexTableKeepsFirstDuplicateAndEmptySlots) {
  namespace detail = ptn::detail::core::common::detail;
  using cases      = decltype(on(
      eq<-2> >> 10, eq<2> >> 20, eq<-2> >> 30, _ >> -1));
  using plan       = detail::dispatch_plan<int, cases::tuple_type>;
  using metadata   = plan::metadata_t;
  static_assert(plan::kind
                == detail::dispatch_plan_kind::static_literal_dense);

  // Check the table builder independently of dispatch: duplicate
  // keys must keep the first source index, and gaps must stay empty
  // even when a default case exists. Check constant evaluation too.
  constexpr auto compiled = detail::
      make_static_literal_case_index_table<metadata,
                                           int,
                                           cases::tuple_type>();
  static_assert(compiled[0] == 0 && compiled[4] == 1);
  static_assert(compiled[2] == metadata::k_invalid_case_index);

  std::array<metadata::case_index_t, metadata::range_size> table;
  table.fill(metadata::k_invalid_case_index);
  detail::fill_static_literal_case_index_table<metadata,
                                               int,
                                               cases::tuple_type>(
      table);
  ASSERT_EQ(table.size(), 5u);
  EXPECT_EQ(table[0], 0);
  EXPECT_EQ(table[1], metadata::k_invalid_case_index);
  EXPECT_EQ(table[2], metadata::k_invalid_case_index);
  EXPECT_EQ(table[3], metadata::k_invalid_case_index);
  EXPECT_EQ(table[4], 1);
  EXPECT_EQ(table, compiled);
  EXPECT_EQ((detail::make_static_literal_case_index_table<
                metadata,
                int,
                cases::tuple_type>()),
            table);
}

TEST(LiteralPattern, RuntimeEqChainSelectsFirstMatchingCase) {
  namespace detail = ptn::detail::core::common::detail;
  const int three  = 3;
  auto      cases  = on(eq<>(1) >> 10,
                  eq<>(three) >> 20,
                  eq<>(3) >> 30,
                  eq<>(1) >> 40,
                  _ >> -1);
  using plan       = detail::dispatch_plan<int,
                                           decltype(cases)::tuple_type>;
  static_assert(plan::kind
                == detail::dispatch_plan_kind::literal_linear);

  // The selection runs before any handler, so duplicate values must
  // still resolve to the earliest case, on borrowed and owned
  // subjects alike.
  int one = 1;
  int x   = 3;
  int y   = 4;
  EXPECT_EQ(match(one) | cases, 10);
  EXPECT_EQ(match(x) | cases, 20);
  EXPECT_EQ(match(y) | cases, -1);
  EXPECT_EQ(match(1) | cases, 10);
  EXPECT_EQ(match(3) | cases, 20);
  EXPECT_EQ(match(4) | cases, -1);
}

TEST(LiteralPattern, RuntimeStringChainUsesTheLiteralPlan) {
  namespace detail        = ptn::detail::core::common::detail;
  const std::string set   = "set";
  auto              cases = on(eq<>("get") >> 1,
                  eq<>(set) >> 2,
                  eq<>("get") >> 3,
                  eq<>("") >> 4,
                  _ >> 0);
  using tuple_t           = decltype(cases)::tuple_type;
  static_assert(
      detail::dispatch_plan<std::string_view, tuple_t>::kind
      == detail::dispatch_plan_kind::literal_linear);
  static_assert(detail::dispatch_plan<std::string, tuple_t>::kind
                == detail::dispatch_plan_kind::literal_linear);
  static_assert(detail::dispatch_plan<const char *, tuple_t>::kind
                == detail::dispatch_plan_kind::literal_linear);

  // The first of two equal strings wins, on borrowed and owned
  // subjects alike.
  const char *get = "get";
  EXPECT_EQ(match(std::string_view("get")) | cases, 1);
  EXPECT_EQ(match(get) | cases, 1);
  EXPECT_EQ(match(std::string("set")) | cases, 2);
  EXPECT_EQ(match(std::string_view("")) | cases, 4);
  EXPECT_EQ(match(std::string("ge")) | cases, 0);
}

TEST(LiteralPattern, StringChainKeepsOtherPlansWhereItDoesNotApply) {
  namespace detail = ptn::detail::core::common::detail;
  // A handler that takes the subject needs the general evaluation.
  auto takes = on(
      eq<>("a") >>
          [](std::string_view s) {
            return static_cast<int>(s.size());
          },
      _ >> 0);
  static_assert(
      detail::dispatch_plan<std::string_view,
                            decltype(takes)::tuple_type>::kind
      == detail::dispatch_plan_kind::sequential);
  // `_` alone is not a run of string literals.
  struct Point {
    int x;
  };
  auto only_wildcard = on(_ >> 1);
  static_assert(detail::dispatch_plan<
                    Point,
                    decltype(only_wildcard)::tuple_type>::kind
                == detail::dispatch_plan_kind::sequential);
  EXPECT_EQ(match(std::string_view("a")) | takes, 1);
}

TEST(LiteralPattern, RuntimeEqChainRunsOnlyTheSelectedHandler) {
  int  calls[4] = {};
  int  fallback = 0;
  auto cases    = on(
      eq<>(5) >> [&] { return ++calls[0]; },
      eq<>(6) >> [&] { return ++calls[1]; },
      eq<>(5) >> [&] { return ++calls[2]; },
      eq<>(7) >> [&] { return ++calls[3]; },
      _ >> [&] { return -(++fallback); });

  for (int value : {5, 6, 7, 8, 5}) {
    match(value) | cases;
  }
  EXPECT_EQ(calls[0], 2);
  EXPECT_EQ(calls[1], 1);
  EXPECT_EQ(calls[2], 0);
  EXPECT_EQ(calls[3], 1);
  EXPECT_EQ(fallback, 1);
}

TEST(LiteralPattern, RuntimeEqChainWithOnlyAFallback) {
  int value = 9;
  EXPECT_EQ(match(value) | on(_ >> 1), 1);
  EXPECT_EQ(match(9) | on(_ >> 2), 2);
}

TEST(LiteralPattern, CasePackIsTupleLike) {
  using pack = decltype(on(eq<>(1) >> 1, _ >> 2))::tuple_type;
  static_assert(std::tuple_size_v<pack> == 2);
  static_assert(std::tuple_size_v<const pack> == 2);
  static_assert(std::is_same_v<std::tuple_element_t<1, pack>,
                               std::decay_t<decltype(_ >> 2)>>);
}

TEST(LiteralPattern, CasePackKeepsValueCategoryOfHandlers) {
  // A temporary pack hands its handlers over as rvalues, so a
  // value handler can move its value out and a move-only capture
  // stays usable. A named pack is only read.
  int  value = 2;
  auto owned = match(value)
               | on(eq<>(1) >> std::string("one"),
                    eq<>(2) >> std::string("two"),
                    _ >> std::string("other"));
  EXPECT_EQ(owned, "two");

  auto pointer = std::make_unique<int>(42);
  EXPECT_EQ(
      match(value)
          | on(
              eq<>(2) >> [p = std::move(pointer)] { return *p; },
              _ >> 0),
      42);

  const auto named = on(eq<>(1) >> std::string("one"),
                        _ >> std::string("other"));
  EXPECT_EQ(match(value) | named, "other");
  int one = 1;
  EXPECT_EQ(match(one) | named, "one");
  EXPECT_EQ(match(one) | named, "one");
}

namespace {
  namespace dispatch = ptn::detail::core::common::detail;

  template <typename Subject, typename Cases>
  constexpr bool is_dense_literal_plan_v =
      dispatch::dispatch_plan<Subject,
                              typename Cases::tuple_type>::kind
      == dispatch::dispatch_plan_kind::static_literal_dense;

} // namespace

// Dense dispatch computes the subject's offset from the smallest
// literal in the key's own unsigned width and lets the switch reject
// offsets past the span. These cases put the span at the ends of the
// key's range, where the subtraction wraps.
TEST(LiteralPattern, DenseDispatchAtTheLowEndOfASignedByte) {
  auto cases = on(eq<std::int8_t(-128)> >> 1,
                  eq<std::int8_t(-127)> >> 2,
                  eq<std::int8_t(-126)> >> 3,
                  _ >> 0);
  static_assert(
      is_dense_literal_plan_v<std::int8_t, decltype(cases)>);

  for (int i = -128; i <= 127; ++i) {
    std::int8_t value    = static_cast<std::int8_t>(i);
    const int   expected = i <= -126 ? i + 129 : 0;
    EXPECT_EQ(match(value) | cases, expected) << i;
    EXPECT_EQ(match(std::int8_t(value)) | cases, expected) << i;
  }
}

TEST(LiteralPattern, DenseDispatchAtTheHighEndOfAnUnsignedByte) {
  auto cases = on(eq<std::uint8_t(253)> >> 1,
                  eq<std::uint8_t(255)> >> 3,
                  _ >> 0);
  static_assert(
      is_dense_literal_plan_v<std::uint8_t, decltype(cases)>);

  for (int i = 0; i <= 255; ++i) {
    std::uint8_t value    = static_cast<std::uint8_t>(i);
    const int    expected = i == 253 ? 1 : i == 255 ? 3 : 0;
    EXPECT_EQ(match(value) | cases, expected) << i;
    EXPECT_EQ(match(std::uint8_t(value)) | cases, expected) << i;
  }
}

TEST(LiteralPattern, DenseDispatchAtTheEndsOfSixtyFourBitKeys) {
  using i64         = std::int64_t;
  using u64         = std::uint64_t;
  constexpr i64 lo  = std::numeric_limits<i64>::min();
  constexpr i64 hi  = std::numeric_limits<i64>::max();
  constexpr u64 top = std::numeric_limits<u64>::max();

  auto low = on(
      eq<lo> >> 1, eq<lo + 1> >> 2, eq<lo + 2> >> 3, _ >> 0);
  auto high = on(
      eq<top - 2> >> 1, eq<top - 1> >> 2, eq<top> >> 3, _ >> 0);
  static_assert(is_dense_literal_plan_v<i64, decltype(low)>);
  static_assert(is_dense_literal_plan_v<u64, decltype(high)>);

  for (i64 value :
       {lo, lo + 1, lo + 2, lo + 3, i64{-1}, i64{0}, hi - 1, hi}) {
    const int expected = value == lo       ? 1
                         : value == lo + 1 ? 2
                         : value == lo + 2 ? 3
                                           : 0;
    EXPECT_EQ(match(value) | low, expected) << value;
  }
  for (u64 value : {u64{0},
                    u64{1},
                    u64{3},
                    top / 2,
                    top - 3,
                    top - 2,
                    top - 1,
                    top}) {
    const int expected = value == top - 2   ? 1
                         : value == top - 1 ? 2
                         : value == top     ? 3
                                            : 0;
    EXPECT_EQ(match(value) | high, expected) << value;
  }
}

TEST(LiteralPattern, DenseDispatchOnBoolKeys) {
  // bool has no std::make_unsigned; its offset uses unsigned char.
  auto flags = on(eq<false> >> 1, eq<true> >> 2, _ >> 0);
  static_assert(is_dense_literal_plan_v<bool, decltype(flags)>);
  bool no  = false;
  bool yes = true;
  EXPECT_EQ(match(no) | flags, 1);
  EXPECT_EQ(match(yes) | flags, 2);
  EXPECT_EQ(match(true) | flags, 2);
}

namespace {
  // The default `int` base is the case from issue #112.
  // NOLINTNEXTLINE(performance-enum-size)
  enum class ScopedKey {
    a,
    b,
    c,
    d
  };
  enum class ScopedByte : std::uint8_t {
    miss = 0,
    lo   = 253,
    mid  = 254,
    hi   = 255
  };
  // NOLINTNEXTLINE(performance-enum-size)
  enum PlainKey {
    pa,
    pb,
    pc
  };
  enum class OtherScoped : std::uint8_t {
    a,
    b,
    c
  };
} // namespace

// Issue #112: `eq<e>` on a scoped enum subject takes the
// dense-table plan, like an unscoped enum or an integer.
TEST(LiteralPattern, ScopedEnumEqUsesDensePlan) {
  auto cases = on(eq<ScopedKey::a> >> 1,
                  eq<ScopedKey::b> >> 2,
                  eq<ScopedKey::c> >> 3,
                  _ >> 0);
  static_assert(is_dense_literal_plan_v<ScopedKey, decltype(cases)>);
  static_assert(
      is_dense_literal_plan_v<const ScopedKey, decltype(cases)>);

  EXPECT_EQ(match(ScopedKey::a) | cases, 1);
  EXPECT_EQ(match(ScopedKey::b) | cases, 2);
  EXPECT_EQ(match(ScopedKey::c) | cases, 3);
  EXPECT_EQ(match(ScopedKey::d) | cases, 0);
  const ScopedKey key = ScopedKey::c;
  EXPECT_EQ(match(key) | cases, 3);

  auto plain = on(eq<pa> >> 1, eq<pb> >> 2, eq<pc> >> 3, _ >> 0);
  static_assert(is_dense_literal_plan_v<PlainKey, decltype(plain)>);
}

TEST(LiteralPattern, ScopedEnumWithByteUnderlyingTypeUsesDensePlan) {
  auto cases = on(eq<ScopedByte::lo> >> 1,
                  eq<ScopedByte::mid> >> 2,
                  eq<ScopedByte::hi> >> 3,
                  _ >> 0);
  static_assert(
      is_dense_literal_plan_v<ScopedByte, decltype(cases)>);

  // `miss` sits below the span, so the offset from the smallest
  // literal wraps in the key's unsigned width.
  EXPECT_EQ(match(ScopedByte::miss) | cases, 0);
  EXPECT_EQ(match(ScopedByte::lo) | cases, 1);
  EXPECT_EQ(match(ScopedByte::mid) | cases, 2);
  EXPECT_EQ(match(ScopedByte::hi) | cases, 3);
}

// A literal of another enum type, or an integer literal, still does
// not compare with a scoped enum subject, so it must not reach the
// dense plan through the underlying type.
TEST(LiteralPattern, ScopedEnumRejectsForeignLiteralsInDensePlan) {
  using foreign_enum = decltype(on(eq<OtherScoped::a> >> 1, _ >> 0));
  using integer      = decltype(on(eq<0> >> 1, _ >> 0));
  static_assert(
      !dispatch::is_static_literal_subject_compatible<
          ptn::detail::core::traits::case_pattern_t<
              std::tuple_element_t<0, foreign_enum::tuple_type>>,
          ScopedKey,
          true>::value);
  static_assert(!dispatch::is_static_literal_subject_compatible<
                ptn::detail::core::traits::case_pattern_t<
                    std::tuple_element_t<0, integer::tuple_type>>,
                ScopedKey,
                true>::value);
}

TEST(Range, MatchesAHalfOpenIntervalOfAnyIntegerType) {
  auto in = [](auto v) {
    return ptn::match(v) | on(ptn::range<-5, 5> >> true, _ >> false);
  };
  EXPECT_TRUE(in(-5));
  EXPECT_FALSE(in(5));
  EXPECT_FALSE(in(4294967295U)); // not -1 after conversion
  EXPECT_TRUE(in(std::uint8_t{4}));
  EXPECT_FALSE(in(std::numeric_limits<long long>::min()));
  static_assert(ptn::range<0, 10>.match(9));

  // As a subpattern, with a binding, and on an owned subject.
  auto first = [](int a, int b) {
    return ptn::match(a, b)
           | on(
               ptn::tup($(ptn::range<0, 10>), _) >>
                   [](int x) { return x; },
               _ >> -1);
  };
  EXPECT_EQ(first(3, 0), 3);
  EXPECT_EQ(first(10, 0), -1);
}
