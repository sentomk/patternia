# Design Overview

Patternia treats pattern matching as a single typed expression over one or
more concrete subjects:

```cpp
using namespace ptn::unqualified;

ptn::match(subject) | on(
  case_1,
  case_2,
  _ >> fallback
);
```

The library is built around four principles:

1. Subject flow is explicit.
2. Matching and binding are explicit and composable.
3. Cases are ordered with first-match-wins semantics.
4. Coverage and dispatch are checked and planned at compile time.

---

## Subject-First Matching

Patternia does not hide the matched value inside a macro-based control-flow
statement. Every match starts with the subject (or multiple subjects via
`ptn::match(a, b, ...)`):

```cpp
ptn::match(x) | on(
  ptn::eq<1> >> "one",
  _          >> "other"
);
```

This keeps matches composable as ordinary C++ expressions that return values
directly.

---

## Immediate Evaluation

`ptn::match(subject)` (or `ptn::match<R>(subject)` with an explicit result
type) captures the subject by reference (lvalues) or by move (rvalues).
Evaluation happens immediately when the `on(...)` case pack is piped in —
there is no mutable chained builder API.

---

## Explicit Binding & Narrowed Handlers

Matching and binding have clear, predictable roles:

- Non-binding patterns (`ptn::is<T>`, `ptn::alt<I>`, `ptn::some`) pass the
  narrowed value directly to a 1-argument handler, or call a 0-argument /
  value handler with no arguments.
- Explicit bindings (`$` / `ptn::bnd` and `$(p)`) select exact slots to bind
  and forward them left to right to guards and handlers:

```cpp
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

ptn::match(p) | on(
  pt($[_ > 0], $) >> [](int x, int y) { return x + y; },
  _               >> 0
);
```

- Lvalue subjects are borrowed as `const &`; rvalue subjects
  (`ptn::match(std::move(x))`) are owned so patterns and guards only observe
  them, and only the winning handler can consume move-only values.

---

## Guards Refine a Case

Guards attach with `[...]`:

- `$[cond]` binds a value and tests `cond` on it.
- `_[cond]` tests `cond` without binding anything.
- Multi-binding patterns accept a lambda guard wrapped in parentheses:
  `pt($, $)[([](int x, int y) { return x == y; })]`.

The evaluation order for each case is:

1. Match the pattern.
2. Evaluate any guard (observing bound values by `const &`).
3. Run the handler on success; on failure, fall through to the next case.

---

## Compile-Time Exhaustiveness & Checked Domains

Every match must cover its subject's domain:

- **Finite domains** (`std::variant`, `bool`, one-byte enumerations,
  `std::optional`/pointers, tuples and nested combinations of them, and
  explicit `on<E>` / `on<ptn::within<L, H>>` domains) are checked for both
  exhaustiveness and unreachable/redundant cases at compile time — no trailing
  `_` is required.
- **Open domains** (unconstrained integers, strings, wider enums, arbitrary
  structs) require a total fallback such as `_` or an unguarded `$`.

```cpp
using Value = std::variant<int, std::string>;

const char *kind(const Value &v) {
  using namespace ptn::unqualified;

  return ptn::match(v) | on(
    ptn::is<int>         >> "int",
    ptn::is<std::string> >> "string"
  );   // exhaustive at compile time
}
```

---

## Compile-Time Dispatch Planning & Performance

All patterns share one ordered matching semantics, while the compile-time
planner lowers common shapes to switch-grade code:

- Dense `ptn::eq<V>` literals -> offset-indexed `switch` (jump/lookup table)
- `std::variant` patterns -> single `switch` on `index()`
- Tuple with a `std::variant` element -> `switch` on the variant element's
  `index()`
- No RTTI, no virtual dispatch, no heap allocation; the evaluation path is
  marked always-inline.

For repeated hot paths whose case pack does construction work, cache the case
pack with `PTN_ON(...)`, `ptn::static_on(...)`, or a `constexpr auto` pack.
