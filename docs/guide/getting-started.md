# Getting Started

This guide takes you from zero to idiomatic Patternia 1.0 in five minutes.

---

## 1. Try It in 10 Seconds

The fastest way to test Patternia is the generated single header:

```bash
curl -LO https://raw.githubusercontent.com/patternia/patternia/v1.0.0-rc.1/single_include/ptn/patternia.hpp
```

Create `hello.cpp`:

```cpp
#include "patternia.hpp"

#include <cstdio>

int main() {
  using namespace ptn::unqualified;

  for (int i = 1; i <= 15; ++i) {
    const char *label = ptn::match(i % 3, i % 5) | on(
      ptn::tup(0, 0) >> "fizzbuzz",
      ptn::tup(0, _) >> "fizz",
      ptn::tup(_, 0) >> "buzz",
      _              >> "number"
    );
    std::printf("%2d -> %s\n", i, label);
  }
}
```

Compile with any C++17 compiler:

```bash
c++ -std=c++17 -O2 hello.cpp && ./a.out
```

For CMake `FetchContent`, `find_package()`, CPM, or vcpkg, see
[Installation](installation.md).

---

## 2. Core Mental Model

Every match has the same pipeline shape:

```cpp
auto result = ptn::match(subject) | on(
  pattern_1 >> handler_1,
  pattern_2 >> handler_2,
  _         >> fallback
);
```

Keep four rules in mind:

1. **First match wins**: cases are checked top to bottom; only the first
   matching case runs its handler.
2. **Matches are expressions**: every handler returns a compatible type (or
   all return `void`), and the match evaluates to the selected handler's
   result.
3. **Handlers can be values, lambdas, or expressions**: `>> 42`,
   `>> [](int x) { return x * 2; }`, and `>> (_ * 2)` are all valid.
4. **Recommended import style**: write `using namespace ptn::unqualified;`
   inside a function or namespace to bring in only `on`, `_`, `$`, and `bnd`,
   while keeping patterns qualified (`ptn::eq`, `ptn::is`, `ptn::has`,
   `ptn::some`, `ptn::tup`). This prevents name clashes with local variables
   and ADL (`using namespace ptn;` still works if you prefer it).

---

## 3. Matching Values & Intervals

Use `ptn::eq<V>` for compile-time constants and `ptn::eq<>(v)` for runtime
values. Dense `ptn::eq<V>` lists compile to a single `switch` / jump table:

```cpp
using namespace ptn::unqualified;

const char *http_class(int code, int custom_code) {
  return ptn::match(code) | on(
    ptn::eq<200>        >> "ok",
    ptn::eq<404>        >> "not found",
    ptn::eq<>(custom_code) >> "custom",
    ptn::range<500, 600>   >> "server error",
    _                   >> "other"
  );
}
```

- `ptn::range<L, H>` matches the half-open integer interval `[L, H)`.
- In C++20 and later, `ptn::eq<V>` also accepts string literals
  (`ptn::eq<"GET">`) and floating-point / structural class-type constants.
- Combine patterns with `ptn::any(...)` / `||`, `ptn::all(...)` / `&&`, and
  `ptn::neg(...)` / `!`. Plain values work directly inside combinators and
  subpatterns: `(ptn::eq<' '> || '\t' || '\n') >> "space"`.

---

## 4. Variants & Compile-Time Exhaustiveness

Use `ptn::is<T>` (by type) or `ptn::alt<I>` (by index) to match
`std::variant`. When a pattern binds nothing explicitly, a 1-argument handler
receives the **narrowed value** automatically — no `$(...)` wrapper needed:

```cpp
using namespace ptn::unqualified;

struct Circle { double r; };
struct Square { double side; };
using Shape = std::variant<Circle, Square>;

double area(const Shape &s) {
  return ptn::match(s) | on(
    ptn::is<Circle> >> [](const Circle &c) { return 3.14159 * c.r * c.r; },
    ptn::is<Square> >> [](const Square &q) { return q.side * q.side; }
  );   // complete: no `_` required
}
```

If you later add `Triangle` to `Shape`, `area` fails to compile until you
handle `ptn::is<Triangle>`. Duplicate or shadowed cases are also rejected at
compile time.

Compile-time exhaustiveness works for:

- `std::variant<Ts...>` (by `ptn::is<T>` or `ptn::alt<I>`)
- `bool` (`ptn::eq<true>`, `ptn::eq<false>`)
- One-byte enumerations (e.g. `enum class State : std::uint8_t`)
- `std::optional<T>` and pointers (`ptn::some` and `ptn::none`)
- Tuples, multi-subject matches, and nested `is`/`alt`/`some` patterns
- Integers constrained with `on<ptn::within<L, H>>`

---

## 5. Optionals & Pointers

`ptn::some` and `ptn::none` work uniformly on `std::optional`, raw pointers,
`std::unique_ptr`, and `std::shared_ptr`:

```cpp
using namespace ptn::unqualified;

int unwrap_or_default(const std::optional<int> &opt) {
  return ptn::match(opt) | on(
    ptn::some(0)        >> 0,
    ptn::some($[_ < 0]) >> [](int x) { return -x; },
    ptn::some           >> [](int x) { return x; },
    ptn::none           >> -1
  );   // exhaustive
}
```

- `ptn::some` passes the contained value / pointee directly to a 1-argument
  handler.
- `ptn::some(subpattern)` tests the inner value against any nested pattern.

---

## 6. Structs, Tuples & Multiple Subjects

### Struct members: `ptn::has<&T::m...>(p...)`

Bind a reusable structural matcher with `constexpr auto`, then pass one
subpattern per listed member:

```cpp
using namespace ptn::unqualified;

struct Point { int x; int y; };
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

const char *locate(const Point &p) {
  return ptn::match(p) | on(
    pt(0, 0)                                        >> "origin",
    pt($[_ > 0], 0)                                 >> "positive x axis",
    pt($, $)[([](int x, int y) { return x == y; })] >> "diagonal",
    _                                               >> "elsewhere"
  );
}
```

- `$` (or `ptn::bnd`) in any slot binds that member; bindings arrive in the
  handler left to right.
- Wrap a lambda guard in extra parentheses `[([](...){...})]` so C++ does not
  parse `[[` as an attribute.
- Single-member checks need no separate syntax: `ptn::has<&Point::y>(0)`.

### Tuples and multiple subjects: `ptn::tup(...)` & `ptn::match(a, b, ...)`

Match `std::tuple`, `std::pair`, `std::array`, or multiple subjects at once:

```cpp
using namespace ptn::unqualified;

int combine(bool lhs, bool rhs) {
  return ptn::match(lhs, rhs) | on(
    ptn::tup(ptn::eq<true>,  ptn::eq<true>)  >> 3,
    ptn::tup(ptn::eq<true>,  ptn::eq<false>) >> 2,
    ptn::tup(ptn::eq<false>, ptn::eq<true>)  >> 1,
    ptn::tup(ptn::eq<false>, ptn::eq<false>) >> 0
  );   // exhaustive across both positions
}
```

---

## 7. Bindings, Guards, Expressions & Return Types

### Bindings and guards

- `$` binds the whole subject; `$(p)` matches `p` and binds its exposed value.
- `ptn::bnd` is the standard C++ spelling of `$` for `-pedantic-errors` or
  `-fno-dollars-in-identifiers` builds (define `PTN_NO_DOLLAR` to disable `$`
  completely).
- `$[cond]` matches, binds, and checks `cond`; `_[cond]` checks `cond`
  without binding anything.
- Single-binding expression handlers avoid lambda boilerplate:

```cpp
using namespace ptn::unqualified;

int clamp_positive(int n) {
  return ptn::match(n) | on(
    $[_ > 100] >> 100,
    $[_ > 0]   >> (_ * 2),
    _          >> 0
  );
}
```

### Explicit result types and handler piping

When branches return different types convertible to a target `R` (such as
`std::variant` alternatives or `std::string`), name `R` once on `ptn::match<R>`:

```cpp
using namespace ptn::unqualified;

struct Celsius { int value; };

std::string label(int code) {
  return ptn::match<std::string>(code) | on(
    ptn::eq<0> >> "ok",
    _          >> "error"
  );
}

Celsius to_celsius(int n) {
  return ptn::match(n) | on(
    $ >> (_ - 32) | ptn::to<Celsius>
  );
}
```

- `ptn::to<T>` constructs `T` from the case's bindings.
- `case | f` pipes the handler's result into `f` without copying bound values.

---

## 8. Checked Domains: `on<E>` and `on<ptn::within<L, H>>`

When a value comes from outside the type system (an integer protocol code or
score), declare its valid domain directly on `on<...>`:

```cpp
using namespace ptn::unqualified;

enum class Status : std::uint8_t { Ok = 0, Retry = 10, Failed = 100 };

const char *describe_status(int raw_code) {
  return ptn::match(raw_code) | on<Status>(
    ptn::eq<Status::Ok>     >> "ok",
    ptn::eq<Status::Retry>  >> "retry",
    ptn::eq<Status::Failed> >> "failed"
  );
}

const char *grade(int score) {
  return ptn::match(score) | on<ptn::within<0, 101>>(
    ptn::range<0, 60>   >> "retry",
    ptn::range<60, 101> >> "pass"
  );
}
```

Both domains validate input **before** dispatch and throw `ptn::bad_domain`
(derived from `std::out_of_range`, or call `std::abort` without exceptions) if
the input is out of domain.

---

## 9. Owned Subjects & Move-Only Types

Lvalues are borrowed (`const T &`). Rvalues (`ptn::match(std::move(x))` or
`ptn::match(make_value())`) are owned by the match context: patterns and
guards inspect them by `const &`, rejected cases leave them untouched, and
only the winning handler receives rvalue bindings:

```cpp
using namespace ptn::unqualified;

int consume(std::unique_ptr<int> ptr) {
  return ptn::match(std::move(ptr)) | on(
    ptn::some($[_ > 0]) >> [](int v) { return v; },
    ptn::some           >> [](int) { return 0; },
    ptn::none           >> -1
  );
}
```

---

## Next Steps

- **[Patterns Cookbook](patterns-cookbook.md)** — Real-world recipes (ASTs,
  state machines, nested structs, move-only pipelines, strict builds).
- **[Common Mistakes](common-mistakes.md)** — Fast fixes for common compiler
  diagnostics.
- **[Performance Tuning](performance-tuning.md)** — Keep matches compiled to
  a single `switch` and cache hot case packs with `PTN_ON`.
- **[API Reference](../api.md)** — Full specification of every pattern and
  utility.
- **[Brainfuck Compiler Example](https://github.com/patternia/patternia/tree/main/examples/brainfuck)** —
  A complete multi-pass compiler written in Patternia 1.0.
