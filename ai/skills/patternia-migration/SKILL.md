---
name: patternia-migration
description: Migrate Patternia 0.9.x code to v1.0 and diagnose Patternia compiler errors (missing cases, redundant cases, built-in shift traps, lambda guard syntax, return type mismatches, PTN_ON captures, and -pedantic-errors). Use when upgrading older Patternia code or troubleshooting build errors.
---

# Patternia v1.0 Migration & Troubleshooting

Use this skill when upgrading Patternia 0.9.x code to v1.0 or fixing compiler
diagnostics from Patternia.

## 1. v0.9.x to v1.0 Replacement Table

| Removed / Changed in v0.9.x | v1.0 Replacement |
|---|---|
| `val<V>` | `ptn::eq<V>` |
| `lit(x)` | `ptn::eq<>(x)` |
| `match(x) \| on<R>(...)` | `ptn::match<R>(x) \| on(...)` |
| `pred(f)` | `_[f]` |
| `rng(lo, hi, closed)` (and `open`, `open_closed`, `closed_open`) | `$[_ >= lo && _ <= hi]` (runtime) or `ptn::range<L, H>` (static `[L, H)`) |
| `lit_ci("ok")` | `_[is_ok_ci]` (caller-defined comparison) |
| `auto [x, y] = pt; pt[x == 0 && y == 0]` | `pt(0, 0)` |
| `$(pt)[x == y] >> (x + y)` | `pt($, $)[([](int x, int y) { return x == y; })] >> [](int x, int y) { return x + y; }` |
| `PTN_BIND(Point, x, y)` | `constexpr auto pt = ptn::has<&Point::x, &Point::y>; pt(...)` |
| `$(is<T>) >> [](const T &v)` (unguarded) | `ptn::is<T> >> [](const T &v)` |
| `ptn::pat::base::...` | Internal (`ptn::detail`); no public custom-pattern base in v1.0 |

## 2. Common Compiler Diagnostics & Fixes

- **`0 >> 1` is not a valid case**:
  C++ parses two built-in operands with `>>` as bit-shift. Write `ptn::eq<0> >> 1`
  or `ptn::eq<>(v) >> 1`.
- **`non-exhaustive match` / `missing_case<...>`**:
  Read the template arguments of `missing_case<...>` for the uncovered
  alternative, enum value, or interval. Either add static cases (`ptn::eq<V>`,
  `ptn::range<L, H>`, `ptn::is<T>`, `ptn::some`/`ptn::none`) or append `_ >> ...`.
  Note that runtime `ptn::eq<>(v)` and guarded cases do not count as coverage.
- **`redundant case` / unreachable case**:
  An earlier case already covers everything this case matches (including enum
  aliases with equal underlying values). Delete the duplicate or put the
  narrower/guarded case first.
- **Syntax error on `pattern[[](...){...}]`**:
  `[[` is parsed as a C++ attribute. Add parentheses: `pattern[([](...){...})]`.
- **No `operator[]` on `ptn::is<T>` / `ptn::some`**:
  Guards attach to binding patterns. Wrap with `$(ptn::is<T>)[...]` or place
  the guard on a binding subpattern `ptn::some($[...])`.
- **Return type deduction failure across branches**:
  Specify the result type once with `ptn::match<R>(x) | on(...)` (especially
  when returning a `std::variant` or `std::string` from string literals).
- **Capture error inside `PTN_ON(...)`**:
  `PTN_ON` stores cases in a function-local `static`. Replace `PTN_ON(...)`
  with `on(...)` when capturing local variables.
- **`$` rejected by `-pedantic-errors` or `-fno-dollars-in-identifiers`**:
  Add `#define PTN_NO_DOLLAR` before `#include <ptn/patternia.hpp>` and use
  `bnd` (`ptn::bnd`).
- **Cannot move from borrowed binding**:
  Lvalues passed to `ptn::match(x)` are borrowed as `const &`. Move the subject
  in (`ptn::match(std::move(x))`) so the winning handler receives rvalues.
