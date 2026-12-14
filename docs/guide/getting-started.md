# Getting Started

## Install

```bash
git clone https://github.com/SentoMK/patternia.git
cd patternia
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Patternia is header-only.
Including `ptn/patternia.hpp` is enough to use the library.

---

## First Match

```cpp
#include <ptn/patternia.hpp>

int classify(int x) {
  using namespace ptn::unqualified;

  return ptn::match(x) | on(
    ptn::eq<0> >> 0,
    ptn::eq<5> >> 5,
    _ >> -1
  );
}
```

Read this as:

1. Start matching `x`.
2. Try the cases in order.
3. Use `_` for the final fallback.

---

## Side Effects and Returned Values

Patternia matches are expressions.
Handlers can return values or perform side effects.

```cpp
using namespace ptn::unqualified;

void log_value(int x) {
  ptn::match(x) | on(
    ptn::eq<1> >> [] { std::cout << "one\n"; },
    ptn::eq<2> >> [] { std::cout << "two\n"; },
    _ >> [] { std::cout << "other\n"; }
  );
}
```

```cpp
using namespace ptn::unqualified;

int score(int x) {
  return ptn::match(x) | on(
    ptn::eq<1> >> 100,
    ptn::eq<2> >> 200,
    _ >> 0
  );
}
```

---

## Binding

Use `$` or `$(...)` when the handler needs data from the match.

```cpp
using namespace ptn::unqualified;

int identity(int x) {
  return ptn::match(x) | on(
    $ >> [](int v) { return v; },
    _ >> 0
  );
}
```

Use `$` to bind the whole subject.
Use `$(...)` to bind under a subpattern.

---

## Guards

Attach a guard with `[]`.

```cpp
using namespace ptn::unqualified;

const char *bucket(int x) {
  return ptn::match(x) | on(
    $[_ > 0 && _ < 10] >> "small",
    _ >> "other"
  );
}
```

To compare fields in a structural guard, bind each field with `$` and
receive its value as a lambda parameter:

```cpp
using namespace ptn::unqualified;

struct Point {
  int x;
  int y;
};

constexpr auto pt = ptn::has<&Point::x, &Point::y>;

bool on_unit_circle(const Point &p) {
  return ptn::match(p) | on(
    pt($, $)[([](int x, int y) { return x * x + y * y == 1; })] >> true,
    _ >> false
  );
}

bool on_diagonal(const Point &p) {
  return ptn::match(p) | on(
    pt($, $)[([](int x, int y) { return x == y; })] >> true,
    _ >> false
  );
}
```

---

## Structural Matching

Use `ptn::has<>` to describe object structure and `$(...)` to bind selected members.

```cpp
using namespace ptn::unqualified;

struct Point {
  int x;
  int y;
};

int sum(const Point &p) {
  return ptn::match(p) | on(
    $(ptn::has<&Point::x, &Point::y>) >> [](int x, int y) {
      return x + y;
    },
    _ >> 0
  );
}
```

---

## Variant Matching

Use `ptn::is<T>` for type-based dispatch and `ptn::alt<I>` for index-based dispatch.

```cpp
using namespace ptn::unqualified;

using Value = std::variant<int, std::string>;

std::string describe(const Value &v) {
  return ptn::match(v) | on(
    ptn::is<int> >> "int",
    $(ptn::is<std::string>) >> [](const std::string &s) {
      return "str:" + s;
    },
    _ >> [] { return std::string("other"); }
  );
}
```

---

## Cached Hot Paths

If the same case pack is reused on a hot path, cache it:

```cpp
using namespace ptn::unqualified;

int classify_fast(int x) {
  return ptn::match(x) | PTN_ON(
    ptn::eq<1> >> 1,
    ptn::eq<2> >> 2,
    _ >> 0
  );
}
```

Or:

```cpp
using namespace ptn::unqualified;

int classify_fast(int x) {
  return ptn::match(x) | ptn::static_on([] {
    return on(
      ptn::eq<1> >> 1,
      ptn::eq<2> >> 2,
      _ >> 0
    );
  });
}
```

---

## Tests

```bash
cmake -S . -B build -DPTN_BUILD_TESTS=ON
cmake --build build --target ptn_tests
ctest --test-dir build --output-on-failure
```

---

## Next

- Read the [API reference](../api.md)
- Read the [design overview](../design-overview.md)
- Continue with the tutorials under `docs/tutorials/`
