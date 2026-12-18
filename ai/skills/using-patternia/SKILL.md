---
name: using-patternia
description: Guide users and coding agents on how to install, write, and use Patternia (https://github.com/patternia/patternia) in C++17+ projects. Use whenever a user asks how to use Patternia, shares the repository URL, asks for Patternia examples or syntax, or wants to integrate Patternia into their codebase.
---

# Using Patternia (v1.0)

Patternia is a header-only C++17+ pattern-matching DSL (`#include <ptn/patternia.hpp>`)
with compile-time exhaustiveness checking, move-aware ownership, and switch-grade
code generation — no RTTI, no virtual dispatch, and no heap allocations.

When a user asks "how do I use Patternia?" (or shares `https://github.com/patternia/patternia`),
give them concise, idiomatic **v1.0** guidance from this skill. Never generate
removed 0.x APIs.

## 1. Installation (Pick One)

- **Single header (fastest, zero setup)**:
  Download `single_include/ptn/patternia.hpp` from a release tag (e.g. `v1.0.0-rc.1`)
  or `main`, include `"patternia.hpp"`, and compile with `-std=c++17`.
- **CMake `FetchContent`**:
  ```cmake
  include(FetchContent)
  FetchContent_Declare(patternia
    GIT_REPOSITORY https://github.com/patternia/patternia.git
    GIT_TAG v1.0.0-rc.1
  )
  FetchContent_MakeAvailable(patternia)
  target_link_libraries(your_target PRIVATE patternia::patternia)
  ```
- **vcpkg / `find_package()`**:
  `find_package(patternia CONFIG REQUIRED)` + `target_link_libraries(target PRIVATE patternia::patternia)`.
- **Compiler minimums**: C++17 or later; GCC 11+, Clang 12+, AppleClang 14+,
  MSVC 19.30+ (VS 2022), or `clang-cl` 18+.

## 2. Canonical v1.0 Style

1. Inside a function or scope, import only the case syntax:
   `using namespace ptn::unqualified;` (exposes `on`, `_`, `$`, `bnd`).
2. Keep `ptn::match` and all pattern names qualified (`ptn::eq`, `ptn::is`,
   `ptn::has`, `ptn::some`, `ptn::none`, `ptn::tup`, `ptn::range`, `ptn::to`)
   so local variables and ADL never clash.
3. For strict `-pedantic-errors` or `-fno-dollars-in-identifiers` builds,
   define `#define PTN_NO_DOLLAR` before including Patternia and use `bnd`
   (`ptn::bnd`) instead of `$`.

## 3. Core Syntax Cheat Sheet

```cpp
#include <ptn/patternia.hpp>
using namespace ptn::unqualified;

auto result = ptn::match(subject) | on(
  pattern_1 >> handler_1,
  pattern_2 >> handler_2,
  _         >> fallback     // omit when cases are compile-time exhaustive
);
```

| Need | Idiomatic v1.0 spelling |
|---|---|
| Compile-time literal (table-optimized) | `ptn::eq<0>`, `ptn::eq<Color::Red>`, C++20 `ptn::eq<"GET">` |
| Runtime value | `ptn::eq<>(v)` (plain values work inside subpatterns/combinators) |
| Static half-open integer interval `[L, H)` | `ptn::range<0, 60>` |
| `std::variant` by type / index | `ptn::is<T>`, `ptn::alt<I>`, `ptn::is<T>(subpattern)` |
| `std::optional` / raw & smart pointers | `ptn::some`, `ptn::some(subpattern)`, `ptn::none` |
| Struct members | `constexpr auto pt = ptn::has<&Point::x, &Point::y>; pt($[_ > 0], 0)` |
| Tuple / pair / array / multi-subject | `ptn::match(a, b) \| on(ptn::tup(0, _) >> ...)` |
| Combinators | `ptn::any(...)` / `\|\|`, `ptn::all(...)` / `&&`, `ptn::neg(...)` / `!` |
| Bind whole subject / subpattern | `$` / `bnd`, `$(p)` / `bnd(p)` |
| Guards (non-binding / binding) | `_[cond]`, `$[cond]`, `pt($, $)[([](int x, int y) { ... })]` |
| Explicit return type | `ptn::match<R>(subject) \| on(...)` |
| Handler sugar | `ptn::to<T>`, `case \| f`, expression handlers `$ >> (_ * 2 + 1)` |
| Checked finite domains | `on<OneByteEnum>(...)`, `on<ptn::within<L, H>>(...)` |
| Move-only / owned subject | `ptn::match(std::move(x)) \| on(...)` |
| Cached stateless case pack | `PTN_ON(...)` or `constexpr auto cases = on(...);` |

## 4. Minimal Idiomatic Example

```cpp
#include <ptn/patternia.hpp>
#include <optional>
#include <variant>

struct Circle { double r; };
struct Rect   { double w; double h; };
using Shape = std::variant<Circle, Rect>;

double area(const Shape &s) {
  using namespace ptn::unqualified;
  return ptn::match(s) | on(
    ptn::is<Circle> >> [](const Circle &c) { return 3.14159 * c.r * c.r; },
    ptn::is<Rect>   >> [](const Rect &r)   { return r.w * r.h; }
  );   // exhaustive: no `_` needed, narrowed value passed directly
}
```

## 5. Never Generate Removed 0.x APIs

Do **not** emit any of the following — they were removed in v1.0:

- `val<V>` / `lit(x)` -> use `ptn::eq<V>` / `ptn::eq<>(x)`.
- `on<R>(...)` for result type -> use `ptn::match<R>(x) | on(...)`.
- `pred(f)` -> use `_[f]`.
- `rng(lo, hi, closed)` -> use `$[_ >= lo && _ <= hi]` or `ptn::range<L, H>`.
- `lit_ci(...)` -> use `_[f]` with an explicit comparison.
- `PTN_BIND` or `auto [x, y] = pt;` -> use `pt(subpattern...)` with `$` in slots.
- `$(ptn::is<T>) >> [](const T &x)` when no guard is attached -> prefer
  `ptn::is<T> >> [](const T &x)`.

## 6. Load More Specific Skills When Needed

- Writing complex nested/exhaustive/owned matches -> load `ai/skills/patternia-patterns/SKILL.md`.
- Migrating 0.9.x code or diagnosing compile errors -> load `ai/skills/patternia-migration/SKILL.md`.
- Optimizing hot paths or checking generated assembly -> load `ai/skills/patternia-performance/SKILL.md`.
- Full worked codebase -> inspect `examples/brainfuck/bf_ptn.hpp` and `docs/guide/getting-started.md`.
