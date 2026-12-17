---
name: patternia-performance
description: Write switch-grade, zero-overhead Patternia matches and verify generated assembly. Use when optimizing hot-path Patternia code, tuning dispatch plans, caching case packs, or debugging unexpected overhead.
---

# Patternia Performance & Codegen Guide

Patternia plans dispatch at compile time and marks its evaluation path
always-inline so optimized (`-O2` / `-O3` / `/O2`) matches compile like
hand-written `switch` statements.

## 1. Keep Matches on Keyed Dispatch Plans

| Match shape | Compile-time plan |
|---|---|
| Dense `ptn::eq<V>` on integral or enum subject (<= 256 cases, span <= 512, density within 4x or 8x for >= 4 literals), optional trailing `_` | Single offset-indexed `switch` (jump/lookup table) |
| `ptn::eq<>(v)` on integral or enum subject, optional trailing `_` | Constant-key selection through one `switch` |
| String constants (`ptn::eq<"...">` in C++20) on string subjects | Inlined length check + character compare (`memcmp`) |
| `std::variant` with `ptn::is<T>` / `ptn::alt<I>` (guarded or not) | Single `switch` on `index()`; each arm tests only cases matching that alternative |
| Tuple with a `std::variant` element (owned or `match(a, b)`) | Switches on the variant element's `index()` first |

Rules to stay on fast paths:
- Prefer `ptn::eq<V>` over `ptn::eq<>(v)` for compile-time constants.
- Keep `_` or `$` last.
- Do not mix guards, `ptn::eq<V>`, and `ptn::eq<>(v)` inside one dense literal
  list; mixing falls back to source-order evaluation. Split guarded cases into
  a separate match if the literal list is hot.
- Build with `-O2`/`-O3` or `/O2`; unoptimized debug builds do not inline the
  dispatch chain.

## 2. Avoid Unnecessary Construction & Copies

- **Value handlers (`p >> val`) copy `val` on hit**:
  Cheap for integers, enums, and `const char *`. Expensive for `std::string`
  or large `std::variant`s. Instead, store a cheap value and convert only on
  hit via `ptn::match<R>(x)` or `| ptn::to<T>`, or construct inside a lambda:
  ```cpp
  ptn::match<std::string>(code) | on(
    ptn::eq<0> >> "ok",
    _          >> "a long fallback description"
  );
  ```
- **Caching case packs**:
  Plain `on(...)` folds away for cheap constants and captureless lambdas.
  Cache with `PTN_ON(...)`, `ptn::static_on(...)`, or `constexpr auto cases = on(...);`
  when constructing the case pack itself allocates or does work. Keep cached
  packs `const` so compilers keep lookup tables in read-only memory.

## 3. Verifying Machine Code

In the Patternia repository, `scripts/check_codegen.py` compiles a single
`extern "C" int ptn_codegen_probe(...)` function at `-O2` and checks for
out-of-line calls, stack spills, branch counts, and instruction parity against
a hand-written `ptn_codegen_reference`:

```bash
python3 scripts/check_codegen.py --compiler g++ --include include \
  --source tests/codegen/literal_dense_64.cpp \
  --reference ptn_codegen_reference
```

See `docs/guide/performance-tuning.md` for full details.
