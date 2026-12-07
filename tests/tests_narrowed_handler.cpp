#include <gtest/gtest.h>

#include <ptn/patternia.hpp>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

using namespace ptn;

namespace {

  struct Circle {
    double r;

    double area() const {
      return 3.0 * r * r;
    }
  };

  struct Square {
    double side;

    double area() const {
      return side * side;
    }
  };

  struct Point {
    int x;
    int y;
  };

  struct Empty {};

  using Shape = std::variant<Circle, Square>;
  using Text  = std::variant<int, std::string>;

  double circle_area(const Circle &c) {
    return c.area();
  }

  double double_val(double x) {
    return x * 2.0;
  }

  struct FinalDoubler final {
    int operator()(const int &v) const {
      return v * 2;
    }
  };

  struct Counts {
    int copies = 0;
    int moves  = 0;
  };

  struct Tracked {
    Counts *counts;
    int     value;

    explicit Tracked(Counts &c, int v) : counts(&c), value(v) {
    }
    Tracked(const Tracked &other)
        : counts(other.counts), value(other.value) {
      ++counts->copies;
    }
    Tracked(Tracked &&other) noexcept
        : counts(other.counts), value(other.value) {
      ++counts->moves;
      other.value = -1;
    }
    Tracked &operator=(const Tracked &)     = default;
    Tracked &operator=(Tracked &&) noexcept = default;
  };

  const Tracked *address_of(const Tracked &t) {
    return &t;
  }

  struct ThrowOnCopy {
    ThrowOnCopy() = default;
    ThrowOnCopy(const ThrowOnCopy &) {
      throw std::runtime_error("copy failed");
    }
    ThrowOnCopy &operator=(const ThrowOnCopy &) = default;
  };

  template <int N>
  struct AltN {
    int value;
  };

  using Variant16 = std::variant<AltN<0>,
                                 AltN<1>,
                                 AltN<2>,
                                 AltN<3>,
                                 AltN<4>,
                                 AltN<5>,
                                 AltN<6>,
                                 AltN<7>,
                                 AltN<8>,
                                 AltN<9>,
                                 AltN<10>,
                                 AltN<11>,
                                 AltN<12>,
                                 AltN<13>,
                                 AltN<14>,
                                 AltN<15>>;

  constexpr int
  constexpr_narrowed_variant(const std::variant<int, double> &v) {
    return match(v)
           | on(
               is<int> >> [](int x) { return x * 2; },
               is<double> >>
                   [](double d) { return static_cast<int>(d); },
               _ >> -1);
  }

  static_assert(constexpr_narrowed_variant(std::variant<int, double>{
                    21})
                == 42);
  static_assert(constexpr_narrowed_variant(std::variant<int, double>{
                    3.5})
                == 3);

} // namespace

TEST(NarrowedHandler,
     VariantTypeAndIndexReceiveAlternativeWithoutDollar) {
  Shape c = Circle{2.0};
  Shape q = Square{4.0};

  auto area = [](const Shape &s) {
    return match(s)
           | on(
               is<Circle> >>
                   [](const Circle &x) { return x.area(); },
               is<Square>() >>
                   [](const Square &x) { return x.area(); },
               _ >> 0.0);
  };

  EXPECT_DOUBLE_EQ(area(c), 12.0);
  EXPECT_DOUBLE_EQ(area(q), 16.0);

  auto by_index = [](const Shape &s) {
    return match(s)
           | on(
               alt<0> >> [](const Circle &x) { return x.r; },
               alt<1>() >> [](const Square &x) { return x.side; },
               _ >> 0.0);
  };

  EXPECT_DOUBLE_EQ(by_index(c), 2.0);
  EXPECT_DOUBLE_EQ(by_index(q), 4.0);
}

TEST(NarrowedHandler, GenericLambdasAndCallableForms) {
  Shape s = Circle{2.0};
  EXPECT_DOUBLE_EQ(
      match(s)
          | on(
              is<Circle> >> [](const auto &c) { return c.r; },
              _ >> 0.0),
      2.0);
  EXPECT_DOUBLE_EQ(
      match(s) | on(is<Circle> >> &Circle::area, _ >> 0.0), 12.0);
  EXPECT_DOUBLE_EQ(
      match(s) | on(is<Circle> >> circle_area, _ >> 0.0), 12.0);

  Text v = std::string("patternia");
  EXPECT_EQ(match(v)
                | on(
                    is<std::string> >>
                        [](auto &str) {
                          static_assert(
                              std::is_same_v<decltype(str),
                                             const std::string &>);
                          return str.size();
                        },
                    _ >> std::size_t{0}),
            9u);

  Text n = 21;
  EXPECT_EQ(match(n) | on(is<int> >> FinalDoubler{}, _ >> -1), 42);

  Point p{3, 4};
  EXPECT_EQ(match(p) | on(_ >> &Point::y), 4);
}

TEST(NarrowedHandler, TypeAndIndexWithNonBindingSubpatterns) {
  constexpr auto circle = has<&Circle::r>;

  Shape small_c = Circle{1.0};
  Shape big_c   = Circle{5.0};

  auto check = [&](const Shape &s) {
    return match(s)
           | on(
               is<Circle>(circle[_ > 2.0]) >>
                   [](const Circle &c) { return c.r; },
               is<Circle>(circle) >>
                   [](const Circle &c) { return -c.r; },
               _ >> 0.0);
  };

  EXPECT_DOUBLE_EQ(check(big_c), 5.0);
  EXPECT_DOUBLE_EQ(check(small_c), -1.0);

  Text forty_two = 42;
  EXPECT_EQ(
      match(forty_two)
          | on(
              is<int>(42) >> [](int x) { return x + 1; }, _ >> 0),
      43);
  EXPECT_EQ(match(forty_two)
                | on(
                    alt<0>(pred([](int x) { return x > 10; })) >>
                        [](int x) { return x * 2; },
                    _ >> 0),
            84);

  // Nested narrowing: variant inside variant.
  using Inner = std::variant<Circle, int>;
  using Outer = std::variant<Inner, std::string>;

  Outer nested = Inner{Circle{3.0}};
  EXPECT_DOUBLE_EQ(match(nested)
                       | on(
                           is<Inner>(is<Circle>) >>
                               [](const Circle &c) { return c.r; },
                           _ >> 0.0),
                   3.0);
}

TEST(NarrowedHandler, NonVariantPatternsReceiveSubject) {
  int value = 7;

  EXPECT_EQ(match(value)
                | on(
                    lit(7) >> [](int x) { return x + 10; }, _ >> 0),
            17);
  EXPECT_EQ(match(value)
                | on(
                    val<7> >> [](int x) { return x * 3; }, _ >> 0),
            21);
  EXPECT_EQ(match(value)
                | on(
                    pred([](int x) { return x > 5; }) >>
                        [](int x) { return x - 1; },
                    _ >> 0),
            6);
  EXPECT_EQ(
      match(value)
          | on(
              neg(lit(0)) >> [](int x) { return x + 1; }, _ >> 0),
      8);
  EXPECT_EQ(match(value)
                | on(
                    all(pred([](int x) { return x > 0; }),
                        pred([](int x) { return x < 10; }))
                        >> [](int x) { return x * 2; },
                    _ >> 0),
            14);
  EXPECT_EQ(match(value) | on(_ >> [](int x) { return x + 2; }), 9);

  constexpr auto pt = has<&Point::x, &Point::y>;
  Point          p{3, 4};
  EXPECT_EQ(match(p)
                | on(
                    pt[([](const auto &members) {
                      const auto &[x, y] = members;
                      return x < y;
                    })] >>
                        [](const Point &q) { return q.x + q.y; },
                    _ >> 0),
            7);
}

TEST(NarrowedHandler, ZeroArgVariadicAndConstantHandlersUnchanged) {
  Text v = 5;

  EXPECT_EQ(match(v) | on(is<int> >> 42, _ >> 0), 42);
  EXPECT_EQ(match(v) | on(is<int> >> [] { return 11; }, _ >> 0), 11);

  // Variadic handlers are callable with zero arguments and receive
  // nothing, as before.
  auto count_args = [](auto &&...xs) {
    return static_cast<int>(sizeof...(xs));
  };
  EXPECT_EQ(match(v) | on(is<int> >> count_args, _ >> -1), 0);

  int n = 9;
  EXPECT_EQ(match(n) | on(_ >> count_args), 0);

  // `to<T>` on `_` remains zero-argument construction `T{}`.
  static_assert(
      std::is_same_v<decltype(match(n) | on(_ >> to<Empty>)),
                     Empty>);
  Point def = match(n) | on(_ >> to<Point>);
  EXPECT_EQ(def.x, 0);
  EXPECT_EQ(def.y, 0);
}

TEST(NarrowedHandler, CombinatorPassesWholeSubject) {
  using V = std::variant<int, double, std::string>;
  V v     = 3.5;

  std::size_t idx = match(v)
                    | on(
                        any(is<int>, is<double>) >>
                            [](const V &subj) {
                              return subj.index();
                            },
                        _ >> std::size_t{99});
  EXPECT_EQ(idx, 1u);

  std::size_t owned_idx = match(V{42})
                          | on((is<int> || is<double>) >>
                                   [](V &&subj) {
                                     return subj.index();
                                   },
                               _ >> std::size_t{99});
  EXPECT_EQ(owned_idx, 0u);
}

TEST(NarrowedHandler, ExpressionAndPipedHandlersUseNarrowedValue) {
  int n = 4;
  EXPECT_EQ(match(n) | on(_ >> (_ + 1)), 5);
  EXPECT_TRUE(match(n) | on(_ >> (_ > 0)));

  Text v = 6;
  EXPECT_EQ(match(v) | on(is<int> >> (_ * 2 + 1), _ >> -1), 13);

  Shape s = Circle{3.0};
  EXPECT_DOUBLE_EQ(
      match(s) | on(is<Circle> >> &Circle::r | double_val, _ >> 0.0),
      6.0);

  // `is<T> >> _ | f` forwards the alternative by reference with zero
  // copies.
  Counts                     counts;
  std::variant<Tracked, int> tv(
      std::in_place_type<Tracked>, counts, 9);
  const Tracked *ptr = match(tv)
                       | on(is<Tracked> >> _ | address_of,
                            _ >> static_cast<const Tracked *>(
                                nullptr));
  EXPECT_EQ(ptr, &std::get<Tracked>(tv));
  EXPECT_EQ(counts.copies, 0);
}

TEST(NarrowedHandler, ExplicitBindingsStillTakePrecedence) {
  constexpr auto           pt = has<&Point::x, &Point::y>;
  std::variant<Point, int> v  = Point{3, 4};

  EXPECT_EQ(
      match(v)
          | on(
              is<Point>($(pt)) >> [](int x, int y) { return x + y; },
              _ >> 0),
      7);
}

TEST(NarrowedHandler, OwnedSubjectMovesNarrowedAlternative) {
  using PtrVariant = std::variant<std::unique_ptr<int>, int>;

  int moved = match(PtrVariant{std::make_unique<int>(19)})
              | on(
                  is<std::unique_ptr<int>> >>
                      [](std::unique_ptr<int> p) { return *p; },
                  is<int> >> [](int x) { return x; },
                  _ >> 0);
  EXPECT_EQ(moved, 19);

  int by_index = match(PtrVariant{std::make_unique<int>(23)})
                 | on(
                     alt<0> >>
                         [](std::unique_ptr<int> p) { return *p; },
                     _ >> 0);
  EXPECT_EQ(by_index, 23);

  // Owned non-variant subject moves into `_` handler.
  int moved_subject = match(std::make_unique<int>(31))
                      | on(_ >> [](std::unique_ptr<int> p) {
                          return *p;
                        });
  EXPECT_EQ(moved_subject, 31);

  // Owned variant with non-binding subpattern still moves the
  // narrowed alternative.
  Counts counts;
  int    val_moved = match(std::variant<Tracked, int>(
                      std::in_place_type<Tracked>, counts, 12))
                  | on(
                      is<Tracked>(pred([](const Tracked &t) {
                        return t.value > 0;
                      })) >>
                          [](Tracked t) {
                            return std::exchange(t.value, -1);
                          },
                      _ >> 0);
  EXPECT_EQ(val_moved, 12);
  EXPECT_EQ(counts.copies, 0);

  // Owned const variant keeps constness.
  auto make_const_variant =
      []() -> const std::variant<int, std::string> {
    return std::string("const");
  };
  std::size_t
      len = match(make_const_variant())
            | on(
                is<std::string> >>
                    [](auto &&s) {
                      static_assert(
                          std::is_same_v<decltype(s),
                                         const std::string &&>);
                      return s.size();
                    },
                _ >> std::size_t{0});
  EXPECT_EQ(len, 5u);
}

TEST(NarrowedHandler, SixteenAlternativeVariantBorrowedAndOwned) {
  auto run_borrowed = [](const Variant16 &v) {
    return match(v)
           | on(
               is<AltN<0>> >>
                   [](const AltN<0> &a) { return a.value + 0; },
               is<AltN<1>> >>
                   [](const AltN<1> &a) { return a.value + 1; },
               is<AltN<2>> >>
                   [](const AltN<2> &a) { return a.value + 2; },
               is<AltN<3>> >>
                   [](const AltN<3> &a) { return a.value + 3; },
               is<AltN<4>> >>
                   [](const AltN<4> &a) { return a.value + 4; },
               is<AltN<5>> >>
                   [](const AltN<5> &a) { return a.value + 5; },
               is<AltN<6>> >>
                   [](const AltN<6> &a) { return a.value + 6; },
               is<AltN<7>> >>
                   [](const AltN<7> &a) { return a.value + 7; },
               is<AltN<8>> >>
                   [](const AltN<8> &a) { return a.value + 8; },
               is<AltN<9>> >>
                   [](const AltN<9> &a) { return a.value + 9; },
               is<AltN<10>> >>
                   [](const AltN<10> &a) { return a.value + 10; },
               is<AltN<11>> >>
                   [](const AltN<11> &a) { return a.value + 11; },
               is<AltN<12>> >>
                   [](const AltN<12> &a) { return a.value + 12; },
               is<AltN<13>> >>
                   [](const AltN<13> &a) { return a.value + 13; },
               is<AltN<14>> >>
                   [](const AltN<14> &a) { return a.value + 14; },
               is<AltN<15>> >>
                   [](const AltN<15> &a) { return a.value + 15; },
               _ >> -1);
  };

  auto run_owned = [](const Variant16 &v) {
    return match(Variant16(v))
           | on(
               is<AltN<0>> >> [](AltN<0> a) { return a.value + 0; },
               is<AltN<1>> >> [](AltN<1> a) { return a.value + 1; },
               is<AltN<2>> >> [](AltN<2> a) { return a.value + 2; },
               is<AltN<3>> >> [](AltN<3> a) { return a.value + 3; },
               is<AltN<4>> >> [](AltN<4> a) { return a.value + 4; },
               is<AltN<5>> >> [](AltN<5> a) { return a.value + 5; },
               is<AltN<6>> >> [](AltN<6> a) { return a.value + 6; },
               is<AltN<7>> >> [](AltN<7> a) { return a.value + 7; },
               is<AltN<8>> >> [](AltN<8> a) { return a.value + 8; },
               is<AltN<9>> >> [](AltN<9> a) { return a.value + 9; },
               is<AltN<10>> >>
                   [](AltN<10> a) { return a.value + 10; },
               is<AltN<11>> >>
                   [](AltN<11> a) { return a.value + 11; },
               is<AltN<12>> >>
                   [](AltN<12> a) { return a.value + 12; },
               is<AltN<13>> >>
                   [](AltN<13> a) { return a.value + 13; },
               is<AltN<14>> >>
                   [](AltN<14> a) { return a.value + 14; },
               is<AltN<15>> >>
                   [](AltN<15> a) { return a.value + 15; },
               _ >> -1);
  };

  Variant16 v0  = AltN<0>{100};
  Variant16 v7  = AltN<7>{100};
  Variant16 v15 = AltN<15>{100};

  EXPECT_EQ(run_borrowed(v0), 100);
  EXPECT_EQ(run_borrowed(v7), 107);
  EXPECT_EQ(run_borrowed(v15), 115);

  EXPECT_EQ(run_owned(v0), 100);
  EXPECT_EQ(run_owned(v7), 107);
  EXPECT_EQ(run_owned(v15), 115);
}

TEST(NarrowedHandler, ExplicitResultCachedAndValuelessVariant) {
  using Result = std::variant<double, std::string>;
  Shape s      = Circle{2.5};

  Result r = match(s)
             | on<Result>(
                 is<Circle> >> [](const Circle &c) { return c.r; },
                 _ >> std::string("other"));
  ASSERT_TRUE(std::holds_alternative<double>(r));
  EXPECT_DOUBLE_EQ(std::get<double>(r), 2.5);

  const auto cached = on(
      is<Circle> >> [](const Circle &c) { return c.area(); },
      _ >> 0.0);
  EXPECT_DOUBLE_EQ(match(s) | cached, 18.75);
  EXPECT_DOUBLE_EQ(match(Shape{Circle{2.0}}) | cached, 12.0);

  EXPECT_DOUBLE_EQ(
      match(s)
          | PTN_ON(
              is<Circle> >> [](const Circle &c) { return c.r; },
              _ >> 0.0),
      2.5);

  // Valueless variant falls through to `_` handler with the subject.
  using BadVariant = std::variant<int, ThrowOnCopy>;
  BadVariant bad   = 1;
  bool       threw = false;
  try {
    bad = ThrowOnCopy{};
  } catch (const std::runtime_error &) {
    threw = true;
  }
  ASSERT_TRUE(threw);
  ASSERT_TRUE(bad.valueless_by_exception());

  bool saw_valueless = match(bad)
                       | on(
                           is<int> >> [](int) { return false; },
                           _ >>
                               [](const BadVariant &v) {
                                 return v.valueless_by_exception();
                               });
  EXPECT_TRUE(saw_valueless);
}
