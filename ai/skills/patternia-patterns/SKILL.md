---
name: patternia-patterns
description: Write idiomatic Patternia 1.0 matches using exhaustiveness checking, narrowed handlers, nested structural/tuple/optional patterns, checked domains (on<E> and on<ptn::within<L, H>>), and move-aware ownership. Use when designing or writing non-trivial Patternia matching code.
---

# Idiomatic Patternia 1.0 Patterns

Use this skill when writing non-trivial matches in Patternia 1.0.

## 1. Let the Compiler Check Exhaustiveness

Omit the trailing `_` whenever the subject has a finite domain so adding a
new alternative or enumerator breaks the build instead of silently falling
through:

- `std::variant<Ts...>`: cover every alternative via `ptn::is<T>` or `ptn::alt<I>`.
- `bool`: cover `ptn::eq<true>` and `ptn::eq<false>`.
- One-byte enumerations (`enum class E : std::uint8_t`): cover every distinct
  enumerator with `ptn::eq<E::...>`.
- `std::optional<T>` and pointers (`T*`, `std::unique_ptr<T>`, `std::shared_ptr<T>`):
  cover `ptn::some` (or `ptn::some(total_subpattern)`) and `ptn::none`.
- Tuples / multi-subject `ptn::match(a, b)` and nested `is`/`alt`/`some`:
  covered across all positions when element domains are finite.
- Bounded integers: constrain with `on<ptn::within<L, H>>` and cover `[L, H)`
  with `ptn::eq<V>` and `ptn::range<L, H>`.

Remember:
- Runtime patterns (`ptn::eq<>(v)`) and guarded cases (`$[cond]`, `_[cond]`)
  never count as compile-time coverage.
- Duplicate or shadowed cases on checkable subjects are compile errors (a
  trailing `_` or `$` after a complete list remains allowed).
- Unmatched runtime values on an exhaustive match without `_` throw
  `std::bad_variant_access` (valueless variant) or `ptn::bad_domain`
  (out-of-domain enum/integer), or call `std::abort()` without exceptions.

## 2. Narrowed Handlers vs Explicit Bindings (`$` / `ptn::bnd`)

- **No guard needed**: omit `$(...)` for `ptn::is<T>`, `ptn::alt<I>`, and
  `ptn::some`. A 1-argument handler receives the narrowed value directly:
  ```cpp
  ptn::is<Circle> >> [](const Circle &c) { return c.r; }
  ptn::some       >> [](int v) { return v; }
  ```
- **Guard needed on `is`/`alt`/`some`**: wrap with `$(...)` or put `$[...]`
  inside:
  ```cpp
  $(ptn::is<Circle>)[([](const Circle &c) { return c.r > 0; })] >> [](const Circle &c) { ... }
  ptn::some($[_ > 0]) >> [](int v) { return v; }
  ```
- **Struct / tuple subpatterns**: place `$` (or `bnd`) at the exact slots to
  bind; bindings arrive left to right in the guard/handler.
- **Lambda guard syntax**: always wrap a lambda inside `[...]` with extra
  parentheses `[([](...){...})]` so C++ does not parse `[[` as an attribute.

## 3. Checked Domains: `on<E>` and `on<ptn::within<L, H>>`

Use explicit domain stages when matching untrusted integers:

```cpp
using namespace ptn::unqualified;

enum class Status : std::uint8_t { Ok = 0, Retry = 10, Failed = 100 };

const char *status_name(int raw) {
  return ptn::match(raw) | on<Status>(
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

Both validate input **before** case dispatch even when `_` is present, and
throw `ptn::bad_domain` on violation.

## 4. Owned Subjects & Move-Only Types

- Lvalues (`ptn::match(x)`) are borrowed (`const T &`).
- Rvalues (`ptn::match(std::move(x))` or `ptn::match(make())`) are owned by
  the match context:
  - Patterns and guards always observe by `const &`; a failed guard leaves the
    subject intact for later cases.
  - Only the winning handler receives rvalue bindings and can consume
    `std::unique_ptr` or move-only structs.
- Works per subject in `ptn::match(lval, std::move(rval))`: each subject keeps
  its own borrow/own policy.

## 5. Multi-Pass Reference Implementation

For real-world usage combining AST/IR `std::variant` dispatch, `has<...>(...)`,
`match(a, b)` peephole fusion, `some`/`none` partial evaluation, static
linting, and opcode dispatch, inspect `examples/brainfuck/bf_ptn.hpp` and
`docs/guide/patterns-cookbook.md`.
