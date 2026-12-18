# Patternia

**Zero-overhead pattern matching for modern C++17 and later.**

Patternia is a single-header C++17 pattern-matching library with compile-time
exhaustiveness checking, move-aware subject ownership, and switch-grade code
generation — with no RTTI, no virtual dispatch, and no heap allocations.

```cpp
#include <ptn/patternia.hpp>

#include <cstdint>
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
  );   // exhaustive at compile time — no trailing `_` required
}
```

---

## Start Here

- **[Getting Started](guide/getting-started.md)** — Five-minute tour of Patternia 1.0: literals, variants, optionals, structs, tuples, exhaustiveness, and ownership.
- **[Installation](guide/installation.md)** — Drop in one header or add Patternia via CMake `FetchContent`, CPM, vcpkg, or `find_package()`.
- **[Patterns Cookbook](guide/patterns-cookbook.md)** — Copy-pasteable recipes for state machines, AST/IR passes, nullable chains, checked domains, and strict `-pedantic` builds.
- **[Common Mistakes](guide/common-mistakes.md)** — What Patternia's compile-time diagnostics mean and how to fix each one in seconds.
- **[Performance Tuning](guide/performance-tuning.md)** — How the compile-time dispatch planner lowers matches to jump/lookup tables and how to verify generated assembly.

## Real-World Example

Looking for a non-trivial codebase using Patternia 1.0 end to end? See
[`examples/brainfuck/`](https://github.com/patternia/patternia/tree/main/examples/brainfuck) —
a multi-pass Brainfuck compiler (lexer, parser, `-O1` peephole optimizer,
`-O2` partial evaluator, 5-rule static linter, C code generator, and bytecode
VM) built with Patternia.

## Reference & Deep Dives

- **[API Reference](api.md)** — Complete reference for every pattern, domain, modifier, and macro.
- **[Tutorials](tutorials/from-control-flow.md)** — Conceptual walkthroughs from `if`/`switch` and other languages to Patternia.
- **[Design Overview](design-overview.md)** — Semantics and matching model.
- **[Performance Notes](performance/index.md)** — Version-by-version dispatch evolution and measurements.
- **[Releases](changelog/releases.md)** & **[Roadmap](roadmap.md)** — Changelog, migration guides, and upcoming work.

---

## Requirements & CI Coverage

- **C++ standard**: C++17 or later (floating-point and string `ptn::eq<V>`
  compile-time literals require C++20).
- **Minimum compilers** (enforced by `cmake/CheckCompilerVersion.cmake`):

| Compiler | Minimum |
|---|---|
| GCC | 11 |
| Clang | 12 |
| AppleClang | 14 |
| MSVC | 19.30 (Visual Studio 2022) |
| clang-cl | 18 (with MSVC 19.30+ toolset) |

- **Tested continuously in CI**: GCC 11/13/14 and Clang 14/16/18 on Linux
  (C++17 through C++26), Apple Clang on macOS (C++17 through C++26), and MSVC
  and `clang-cl` on Windows (C++17 through C++23).
