---
hide:
  - navigation
---

# Roadmap

This page lists the features planned for upcoming Patternia releases,
grouped by the version they are expected to ship in. It describes
direction, not a promise: scope, names and syntax can still change
before a release, and a feature can move to a later version.

Syntax shown for unreleased features is the current design. A section
marked implemented is available on the development branch; other
examples are proposals, not APIs available today.

Each version has one status:

| Status | Meaning |
|---|---|
| **Released** | Shipped. See the linked release note. |
| **In progress** | Being designed or implemented now. |
| **Planned** | Scheduled for this version, work not started. |
| **Exploring** | Not scheduled. Needs a design decision or user demand first. |

Feedback on any item is welcome in
[GitHub issues](https://github.com/sentomk/patternia/issues).

---

## Delivery sequence

| Version | Main additions |
|---|---|
| v1.0 | Stable API: explicit result types, `ptn::to<T>` / `| f` / `ptn::bnd`, narrowed-value handlers, nested and multi-subject patterns, exhaustiveness, checked intervals, complete enum domains, and removal of deprecated API |
| v1.1 | Broader performance work, reflection, and positional constructor patterns |

Move-aware binding comes before the handler sugar; finite-domain
coverage comes before the nested pattern-matrix analysis. These are
delivery dependencies, not claims that the planned APIs exist today.

---

## v1.0 — Stable API: result types, nested patterns, and exhaustiveness { data-toc-label="v1.0" }

**Status:** In progress

This release combines the handler sugar already on `main` with a
smaller, more uniform binding surface, nested and multi-subject
patterns, and compile-time exhaustiveness checking with explicit value
domains. It follows v0.9.7 directly: Patternia has almost no users yet,
so there is no v0.10 release, and API deprecated on the way is removed
here instead of after a deprecation release.

### Stable API

- API freeze, with a migration guide from 0.x. From v1.0, removing or
  renaming API needs a deprecation in a minor release and the next
  major release (see `CONTRIBUTING.md`).
- Full compiler matrix in CI: GCC, Clang and MSVC, including an MSVC
  C++17 configuration and macOS with Apple Clang.
- No benchmarked `std::variant` scenario slower than `std::visit`.

### Explicit result type

**Implemented.** See [`ptn::match<R>`](api.md#match-result).

`ptn::match<R>(x)` fixes the match result type once, as `std::visit<R>`
does. Every handler result must be convertible to `R`; deduced
`ptn::match(x)` remains available. The result type moved there from
`on<R>`, so that `on<D>` can name a domain (#186).

```cpp
enum class Action { Start, Stop };
using Result = std::variant<Started, Stopped>;

ptn::match<Result>(action) | on(
  ptn::eq<Action::Start> >> Started{},
  _                      >> Stopped{}
);
```

Result typing is independent of coverage: `match<R>` neither supplies a
fallback nor makes a partial match exhaustive. Invalid branch results
must be diagnosed even if that branch is not selected at run time.

### Construction and pipe sugar

**Implemented.** See [`ptn::to<T>`](api.md#to) and
[`case | f`](api.md#case-pipe).

`ptn::to<T>` is a callable that constructs `T` from the case's bindings,
and `p >> h | f` passes the handler's result to `f`. Both are syntax
sugar for a one-line lambda: they run only when the case is selected
and add no rules of their own.

```cpp
struct Point { int x; int y; };

ptn::match(p) | on($(pt) >> ptn::to<Point>, _ >> ptn::to<Point>);
ptn::match(n) | on($ >> (_ * 2 + 1) | ptn::to<Celsius>);
ptn::match(text) | on($ >> _ | parse);
```

This replaces the earlier `make<T>(expressions...)` and
`call(f, expressions...)` design, which read like function calls.
`call(build)` with no arguments was never needed: `p >> build`, a
callable handler, already waits until its case is selected.

### Standard binding spelling: `ptn::bnd` {#standard-binding-spelling-bnd}

**Implemented.** See [`ptn::bnd`](api.md#bnd).

`ptn::bnd` is the standard C++ spelling of `$` for builds that enable
`-pedantic` or `-fno-dollars-in-identifiers`. Defining `PTN_NO_DOLLAR`
before including Patternia omits `$` completely and leaves `ptn::bnd` as the
only spelling.

### Narrowed values for non-binding patterns

**Implemented.** See [`pattern >> handler`](api.md#pattern-handler).

When a pattern binds nothing, a handler can accept the narrowed value
directly without wrapping the pattern in `$(...)`:

```cpp
ptn::is<Circle> >> [](const Circle &c) { return c.r; }
ptn::is<Circle> >> [](const auto &c) { return c.r; }
```

Resolution for a pattern with no explicit bindings:

- A handler callable with no arguments is called with none, as today.
  Constant handlers and variadic handlers such as `[](auto &&...xs)`
  stay unchanged.
- Otherwise, a handler callable with the narrowed value receives it:
  the alternative for `ptn::is<T>` / `ptn::alt<I>` (including when given a
  subpattern), the pointee for `ptn::some`, and the subject for any other
  pattern. Generic lambdas follow the same rule.
- Otherwise, the existing handler-signature diagnostic is reported.

A combinator such as `ptn::any(ptn::is<A>, ptn::is<B>)` passes the subject itself, not
`A` or `B`, because C++ has no `A | B` type to narrow to. `$` / `ptn::bnd`
now has one job: selecting parts of a value to bind.

### Guards that bind nothing: `_[cond]`

**Implemented.** See [`_[cond]`](api.md#wildcard-guard).

`_[cond]` matches a value that satisfies `cond` and binds nothing, as
`$[cond]` does with a binding. It tests a member or element without
changing what the handler receives: `pt(_[is_prime], 0)`. It replaces
`ptn::pred(f)`, which was removed in v1.0 (#163; see
[Removed in v1.0](api.md#removed)).

### Subpatterns on members

**Implemented (experimental).** See
[`ptn::has<...>(p...)`](api.md#has-subpatterns).

`ptn::has<...>` takes one subpattern per listed member, including single
members, so no separate projection pattern is needed:

```cpp
ptn::match(p) | on(
  ptn::has<&Point::x, &Point::y>(0, 0) >> "origin",
  ptn::has<&Point::x, &Point::y>(_, 0) >> "on x axis",
  ptn::has<&Point::y>(0)               >> "on x axis",   // same as above
  _                                    >> "elsewhere"
);
```

Patterns nest to any depth, and the bindings of the subpatterns are
concatenated in the order they are written. The new nested and
multi-subject patterns ship as an experimental API for one minor
version before their syntax is frozen.

### Subpattern bindings and inline guards

**Implemented (experimental)** for member subpatterns. See
[`ptn::has<...>(p...)`](api.md#has-subpatterns).

`$` (or `ptn::bnd`) can appear at any subpattern position. Each `$` binds
the value at its position, and handlers receive bindings from left to
right.

A condition on a single field attaches directly at that slot as
`$[...]`. A guard or handler that combines multiple bindings uses a
lambda:

```cpp
constexpr auto pt    = ptn::has<&Point::x, &Point::y>;
constexpr auto order = ptn::has<&Order::sku, &Order::qty, &Order::unit>;

ptn::match(p) | on(
  pt(0, 0)                                        >> "origin",
  pt($[_ > 0], 0)                                 >> "positive x axis",
  pt($, $)[([](int x, int y) { return x == y; })] >> "diagonal",
  _                                               >> "elsewhere"
);

ptn::match(e) | on(
  ptn::is<Order>(order(_, 0, _))          >> 0,
  ptn::is<Order>(order($, $[_ > 100], $)) >> [](const std::string &s, int q, int u) {
                                               log_bulk(s);
                                               return q * u * 9 / 10;
                                             },
  ptn::is<Order>(order(_, $, $))          >> [](int q, int u) { return q * u; },
  ptn::is<Refund>                         >> 0
);
```

Single-binding cases continue to work with `_` in guards and expression
handlers, such as `ptn::some(ptn::is<Circle>(ptn::has<&Circle::r>(ptn::bnd)))[ptn::_ > 0.0]`.

### Tuple patterns and multiple subjects

**Implemented (experimental).** See [`ptn::tup`](api.md#tup) and
[`ptn::match(a, b, ...)`](api.md#match-multiple). Coverage across
positions follows.

`ptn::tup(...)` matches a tuple-like subject element by element, and
`ptn::match(a, b, ...)` matches several subjects together:

```cpp
for (int i = 1; i <= 100; ++i) {
  ptn::match(i % 3, i % 5) | on(
    ptn::tup(0, 0) >> [] { std::puts("fizzbuzz"); },
    ptn::tup(0, _) >> [] { std::puts("fizz"); },
    ptn::tup(_, 0) >> [] { std::puts("buzz"); },
    _              >> [i] { std::printf("%d\n", i); }
  );
}
```

Multiple subjects extend the ownership rules introduced in v0.9.6:
each lvalue is borrowed and each rvalue is owned for the duration of
the match. Nested bindings preserve that policy. Failed subpatterns
and guards must leave owned values available to later cases.

### `ptn::some` / `ptn::none` {#some-none}

**Implemented:** patterns for the two states of `std::optional`, raw
object pointers, and single-object `std::unique_ptr` and `std::shared_ptr`.
See [optional and pointer matching](api.md#some-none).

```cpp
std::optional<int> v = find(id);

ptn::match(v) | ptn::on(
  ptn::some(0)                    >> 0,
  ptn::some(ptn::bnd[ptn::_ < 0]) >> [](int x) { return -x; },
  ptn::some                       >> [](int x) { return x; },
  ptn::none                       >> -1
);
```

### Exhaustiveness checking

**Implemented** for `std::variant`, `bool`, optional and pointer
subjects, enumerations with a one-byte underlying type and the `on<E>`
domain, integers in `on<ptn::within<L, H>>`, tuple-like and multiple
subjects, nested patterns, a last case that matches every value, and
redundant cases on those subjects. See
[Exhaustive matches](api.md#exhaustive-matches). Wider enumerations
follow with a metadata provider or C++26 reflection.

The compiler checks that a match covers every case, and rejects cases
that can never be selected. `on<D>` names a domain that cannot be
inferred from the subject type: `on<E>` for the enumerator values of an
enumeration, and `on<ptn::within<L, H>>` for an integer interval.

A match no longer needs a trailing `_` when its cases cover every
possible value of the subject:

```cpp
using Shape = std::variant<Circle, Square, Triangle>;

double area(const Shape &s) {
  return ptn::match(s) | on(
    ptn::is<Circle>   >> [](const Circle &c) { return c.area(); },
    ptn::is<Square>   >> [](const Square &q) { return q.area(); },
    ptn::is<Triangle> >> [](const Triangle &t) { return t.area(); }
  );   // no `_` needed
}
```

If a case is missing, for example `Triangle`, the match does not
compile. Because C++17 `static_assert` messages are fixed strings, the
missing case is surfaced through a template argument in the diagnostic
(for example by failing inside `missing_case<Triangle>`), alongside a
message explaining how to fix it. C++26 user-generated `static_assert`
messages (P2741) can improve the presentation later.

A trailing `_` or `$` after a complete list stays allowed, so existing
code keeps compiling.

### Subjects that can be checked

| Subject | Covered when the cases include |
|---|---|
| `std::variant<Ts...>` | every alternative, by type or by index |
| `bool` | `ptn::eq<true>` and `ptn::eq<false>` |
| Enumeration with complete compile-time metadata | `ptn::eq<E::x>` for every distinct enumerator value |
| Integer constrained by `ptn::within<L, H>` | static literals/ranges covering every value in `[L, H)` |
| `std::optional` / pointer | `ptn::some` (with a total subpattern) and `ptn::none` |
| Tuple / multi-subject / nested patterns | pattern-matrix coverage across all positions |
| Any subject | a case that matches every value, such as `_` or `$` |

An enumeration can be checked when it has a fixed underlying type of
one byte, such as `std::uint8_t`. Nothing else has to be written:

```cpp
enum class Coin : std::uint8_t { Penny, Nickel, Dime, Quarter };

int value_in_cents(Coin c) {
  return ptn::match(c) | on(
    ptn::eq<Coin::Penny>   >> 1,
    ptn::eq<Coin::Nickel>  >> 5,
    ptn::eq<Coin::Dime>    >> 10,
    ptn::eq<Coin::Quarter> >> 25
  );   // complete, no `_` needed
}
```

C++17 cannot list the enumerators of an enumeration, so Patternia finds
them at compile time: it tries every value of the underlying type (256
for an 8-bit type, two for `bool`) and keeps the ones the compiler
names as enumerators. Every value is tried, so no enumerator can be
missed, and the list follows the enumeration as it changes. Adding
`HalfDollar` to `Coin` makes every match on `Coin` without `_` fail to
compile until it handles the new value.

Detection relies on how the compiler prints enumeration values. If
Patternia does not recognize a compiler's output, detection is turned
off and these enumerations need `_`, as they do today. Detection never
reports a match as complete when it is not.

The cost is portability: a match on `Coin` without `_` that compiles
with one compiler fails to compile with a compiler whose output is not
recognized. GCC, Clang, MSVC and clang-cl are verified. Code that must
build with other compilers should keep `_`.

One-byte detection is an optional metadata source, not an API
requirement. Ordinary `enum class E` with the default `int` underlying
type is supported through a complete compile-time metadata provider:
an adapter to existing enum metadata or an explicit enumerator list.
The customization spelling is to be finalized during implementation.
Do not require applications to change an enum's representation to use
Patternia.

An explicit list is a completeness contract maintained by its author;
C++17 cannot detect a newly declared enumerator omitted from that
list. Automatic detection and reflection avoid that maintenance gap.
With C++26 reflection, complete metadata no longer needs registration;
see [v1.1](#v11-performance-and-c26-reflection).

Without reliable metadata, an ordinary enum match still needs a
fallback, and requesting `on<E>` is a compile-time error naming
the missing metadata. Scanning part of a wide underlying type never
counts as complete discovery.

Unconstrained integers, floating-point values and strings still need
a total fallback such as `_` or `$` in this release.

### Checked integer intervals: `ptn::within<L, H>` {#checked-integer-intervals-withinl-h}

**Implemented.** See [`on<ptn::within<L, H>>`](api.md#on-within) and
[`ptn::range<L, H>`](api.md#range).

`on<ptn::within<L, H>>` restricts an integral subject to the half-open
interval `[L, H)` and preserves its value type. Bounds are compile-time values;
empty, reversed, or incompatible bounds are rejected.

```cpp
ptn::match(n % 3u) | on<ptn::within<0u, 3u>>(
  ptn::eq<0u> >> "zero",
  ptn::eq<1u> >> "one",
  ptn::eq<2u> >> "two"
);
```

The companion static pattern `ptn::range<L, H>` matches an integer
interval, so a large domain does not need one case per value:

```cpp
ptn::match(score) | on<ptn::within<0, 101>>(
  ptn::range<0, 60>   >> "retry",
  ptn::range<60, 101> >> "pass"
);
```

`ptn::within` constrains the input; `ptn::range` is a case pattern. Both use
half-open bounds. Coverage uses interval operations, not one template
instantiation per integer. Signedness and boundary checks must not
narrow or wrap values before deciding whether they are in range.

### Complete enum domains: `on<E>` {#complete-enum-domains-domaine}

**Implemented** for enumerations with a one-byte underlying type. See
[`on<E>`](api.md#on-domain).

`on<E>(...)` checks that the subject, an `E` or an integer, is an
enumerator of `E`, then matches the cases against it as an `E`.

```cpp
enum class Status : std::uint8_t { Ok = 0, Retry = 10, Failed = 100 };

ptn::match(code) | on<Status>(
  ptn::eq<Status::Ok>     >> handle_ok,
  ptn::eq<Status::Retry>  >> retry,
  ptn::eq<Status::Failed> >> handle_failure
);
```

The domain above is `{0, 10, 100}`, not the interval `[0, 101)`.
Aliases with equal values count once. Membership is checked before
conversion to the enum's underlying type: a large integer does not
wrap into a valid enumerator. Wider underlying types follow with a
metadata provider or C++26 reflection.

For a subject already of type `E`, `ptn::match(e) | on(...)` infers the
domain from the same enumerator list. `on<E>` additionally rejects a
value that is no enumerator before case evaluation, even with `_`.

### Domain contracts and pipeline boundaries

Both domains validate input before any case or handler runs. A value
outside the declared interval or set throws `ptn::bad_domain`, derived
from `std::out_of_range`, or calls `std::abort` without exceptions, even
if the case pack has `_`: the fallback covers the declared domain, not a
broken domain contract.

The proof's domain comes from the type or an independent declaration,
never from the case list itself: inferring `{0, 1}` from cases for 0
and 1 would hide a missing case for 2. A guard cannot serve as an
unchecked assertion about the domain.

`on(...)` remains the terminal stage that sees the subject, its domain,
and the complete case list. The domain is part of it, `on<D>(...)`, so
no stage sits between `ptn::match(...)` and `on(...)`.

Acceptance tests cover missing values, overlapping static intervals,
enum aliases, absent metadata, negative/unsigned boundaries, and
integers that would become valid only after truncation. They also
verify that a domain violation runs no selected handler and cannot be
hidden by `_`, and that guards do not create false coverage proofs.

### Patterns that count as coverage

- `ptn::is<T>` and `ptn::alt<I>`, with or without `$(...)`.
- `ptn::is<T>(p)` and `ptn::alt<I>(p)` when `p` matches every value of that
  alternative, such as `_`, `$`, or `ptn::has<...>` with no member
  subpatterns or with member subpatterns that all match every value.
- `ptn::some` / `ptn::some(p)` (when `p` is total) and `ptn::none`.
- `ptn::eq<V>` for `bool` and for enumerations that can be checked.
- `ptn::eq<V>` and `ptn::range<L, H>` cover integer values inside a domain
  established by `ptn::within`. Interval unions can prove full coverage.
- `ptn::any(...)` and `||` cover the union of what their operands cover, so
  `(ptn::is<Square> || ptn::is<Triangle>)` covers both alternatives.

Cases with a guard, and patterns whose result is only known at run
time, such as `ptn::eq<>(...)`, `_[cond]` and plain values in subpatterns
(like `ptn::has<&Point::x>(0)` or `Coin::Penny >> 1`), never count as
coverage. When a match is not exhaustive and contains a runtime literal
that would have closed the gap, the diagnostic suggests `ptn::eq<...>`.

### Exhaustiveness for nested and multi-subject matches

**Implemented** for multiple subjects and tuple-like subjects (#195),
and for subpatterns of `ptn::is`, `ptn::alt` and `ptn::some` (#198).
See [Exhaustive matches](api.md#exhaustive-matches). Structural
patterns, `ptn::has<...>(...)`, still need a subpattern that matches
every value.

Exhaustiveness checking extends to `ptn::tup(...)`, `ptn::some` / `ptn::none`,
`ptn::has<...>(...)`, and nested variants using a pattern-matrix algorithm.
A missing combination is reported at compile time. For very large
matches the check stops at a fixed limit and asks for `_` instead.

### Redundant cases

**Implemented** for every subject whose coverage is checked.

A case that can never be selected because earlier cases already cover
everything it matches is a compile-time error, for `ptn::is<T>`,
`ptn::alt<I>`, `ptn::eq<true>` / `ptn::eq<false>`, `ptn::some` /
`ptn::none`, combinators, and any case after a complete list. A
trailing `_` or `$` stays allowed. Enumerations, tuples and nested
patterns are checked with their coverage.

This is a breaking change: code that compiled with an unreachable case
stops compiling. The v1.0 release notes list it, and the error names
the case to delete.

Enumerators that share a value are one case. If `E::Alias` has the
same value as `E::A`, then `ptn::eq<E::A>` and `ptn::eq<E::Alias>` match the
same value: either one covers it, and writing both is a redundant case.

### When no case matches at run time

**Implemented.**

Two kinds of values can reach a complete match without matching any of
its cases:

- A `std::variant` that is valueless after an exception during
  assignment. In a match without `_`, it throws
  `std::bad_variant_access`, the same as `std::visit`, or calls
  `std::abort` when exceptions are disabled.
- An enumeration value that is not an enumerator, such as
  `static_cast<Coin>(200)`. In a match without `_`, it throws
  `ptn::bad_domain`, or calls `std::abort` without exceptions, and never
  falls through silently.

Without an explicit domain stage, a match with `_` sends both to `_`,
as it does today. An explicit `on<E>` instead rejects an invalid
enum value before dispatch, even when `_` is present.

Flag-style enumerations routinely hold values that are not
enumerators. With
`enum class Perm : std::uint8_t { Read = 1, Write = 2, Exec = 4 }`, a
combined value such as `Read | Write` is one of them, so match
flag-style enumerations with `_`.

### Removed in v1.0

The API below was deprecated in v0.9 and is removed before the v1.0
release; [Removed in v1.0](api.md#removed) gives the replacements.
`ptn::val<V>` and `ptn::lit(x)` were removed without a warning first,
replaced by `ptn::eq<V>` and `ptn::eq<>(x)` (#167).

- **Removed.** `ptn::rng(lo, hi, mode)` and its four mode tags (`closed`, `open`,
  `open_closed`, `closed_open`). Guard expressions (`$[_ >= 0 && _ <= 10]`)
  already express runtime interval checks, and `ptn::range<L, H>` covers
  static intervals that participate in exhaustiveness.
- **Removed.** `ptn::lit_ci(value)`. Its ASCII-only case folding is a domain choice;
  a guard such as `_[f]` with a comparison the caller writes
  expresses it and any other folding rule.
- **Removed.** `ptn::pred(f)`. `_[f]` matches the same values, binds nothing, and uses the
  guard syntax (#163).
- **Removed.** Member names through a tuple-like `ptn::has<...>`
  (`auto [x, y] = pt`) and `PTN_BIND`. A structured binding picks its
  member by position. Writing `auto [y, x] = pt` or reordering the
  members of `pt` silently swaps the names. `$` and `$[...]` in
  subpattern positions bind the slot they are written in and need no
  block-scope declaration, so they also work in `PTN_ON`:

  ```cpp
  pt[x == 0 && y == 0]   // removed
  pt(0, 0)               // subpattern literals

  $(pt)[x == y]                                  // removed
  pt($, $)[([](int x, int y) { return x == y; })]  // lambda guard
  ```

  An expression handler that combines several member names, such as
  `$(pt) >> x * 10 + y`, becomes a lambda handler.
- **Removed.** `ptn::pat::base`: the base classes and traits Patternia's own patterns
  are built on (`pattern_base`, `binding_pattern_base`, `binding_args`,
  `narrowed_subject`). They move to `ptn::detail` without a deprecation
  period, as the rest of the implementation did. A supported interface
  for user-defined patterns is under [Exploring](#exploring).

---

## v1.1 — Performance and C++26 reflection { data-toc-label="v1.1" }

**Status:** Planned

### Broader performance work

This extends the ownership and binding work introduced in v0.9.6.

- Benchmarks for the default and call spellings, variants with 9 to 15
  alternatives, binding patterns, and nested and multi-subject matches.
- Investigate the scenarios that are currently slower than
  `std::visit` or a hand-written `switch`, and optimize the common
  shapes of the new nested patterns.
- Publish the benchmark scripts and method so that "not slower than
  `std::visit`" is reproducible.

### C++26 reflection mode (experimental)

When the compiler supports C++26 static reflection, the same structural
API accepts reflections in place of pointers to members:

```cpp
constexpr auto pt = ptn::has<^^Point::x, ^^Point::y>;
ptn::match(p) | on(pt($, 0) >> [](int x) { return x; }, _ >> 0);
```

Reflection mode also enables:

- complete enum metadata for any underlying type without registration,
  shared by ordinary matches and `on<E>`,
- positional destructuring of aggregates without listing members.

Reflection mode is off by default and does not change behavior in
C++17 or C++20.

### Constructor-style patterns (experimental)

`ptn::of<T>(patterns...)` is the candidate spelling for matching a type and
its positional fields together. For a variant it first selects `T`;
for a direct `T` subject it destructures that object. It lowers to the
same structural patterns, bindings, and coverage analysis as `ptn::has`.

```cpp
ptn::match(event) | on(
  (ptn::is<Quit> || ptn::of<Key>('q', true)) >> quit,
  ptn::of<Key>($(ptn::any('h', 'j', 'k', 'l')), false) >> navigate,
  (ptn::is<Resize> || ptn::is<Expose>) >> redraw,
  _ >> ignore
);
```

Here `Key` has fields `code` and `ctrl` in that order; `navigate`
receives the bound character. Field order is part of the pattern's
contract. Prefer named member patterns for larger or evolving types.

C++26 reflection supplies aggregate decomposition. A C++17 path may
use an explicit decomposition adapter; its protocol must be settled
before shipping it. Unregistered, unrestricted aggregate reflection
is not promised for C++17. Keep this syntax separate from `ptn::is<T>(p)`,
whose single subpattern continues to match the whole alternative.

---

## Exploring

Not scheduled for any version. Each needs a design decision or a
concrete use case first.

- **Single-pattern test.** `matches(x, p)` returns `bool` without a
  case list, for use in `if` conditions and `static_assert`.
- **User-defined patterns.** A stable interface, perhaps `ptn::custom`,
  for writing a pattern: how it matches, what it binds, how it
  narrows the subject, and whether it counts as coverage. Today's base
  classes are internal and change with the engine.
- **View patterns.** `view(f, p)` matches `p` against `f(v)`, after
  Haskell's view patterns (#160). It saves repeating a derived value
  in a guard and its handler; a handler that binds the whole value and
  computes it once already does that, so it waits for a concrete use
  case.
- **Custom alternative types.** A customization point that lets user
  types such as `Result<T, E>` work with `ptn::is<T>` and exhaustiveness
  checking, beyond `std::variant`.
- **`std::expected` patterns.** Value and error states, including
  `expected<T, T>`.
- **Positional aggregate destructuring in C++17.** Field-counting
  techniques limit this to small aggregates without base classes; the
  alternative is to wait for reflection mode.
- **Sequence patterns.** Matching the head and rest of a `vector` or
  `array`.
- **Conditional expression handlers.** `iif(cond, a, b)` would evaluate
  only the chosen expression. Construction and single-value calls
  shipped as `ptn::to<T>` and `| f` in v1.0; conditional evaluation still
  needs a concrete use case.
- **Several values in one call.** `(x, y * 2) | ptn::to<Point>` would pass
  transformed bindings to one call. Declined for now: it needs an
  overloaded comma operator, which every comma fold over placeholder
  expressions (in Patternia and in user code) would pick up silently;
  it makes `| f` unpack a tuple result but not a handler's own
  `std::pair`; and each element needs its own forwarding, lifetime
  and repeated-consumption rules. A lambda covers the case today.
- **More value types on the left of `>>`.** Accepting any
  equality-comparable type, not only arithmetic, enum and string
  types.
- **Values carrying domain metadata.** A customization point could
  let a bounded business type supply its own complete domain, avoiding
  a repeated `ptn::within` stage. An unsigned `mod<N>(x)` could return such
  a value with domain `[0, N)`. The name and ownership protocol are
  exploratory; signed remainder semantics and valid nonzero divisors
  must be explicit. Do not grow a general arithmetic DSL merely to
  remove one domain declaration.

---

## Released

Recent releases. Earlier versions are in the
[release notes](changelog/releases.md).

| Version | Highlights |
|---|---|
| [v0.9.7](changelog/v0.9.7.md) | Hotfix: the installed package includes every header (v0.9.6 left four out) |
| [v0.9.6](changelog/v0.9.6.md) | `$` as the final fallback; expression handlers; plain values inside patterns; `match(std::move(x))` owns the subject; literal and variant matches compile like a hand-written `switch` on GCC |
| [v0.9.5](changelog/v0.9.5.md) | `has<...>` is tuple-like for macro-free member names; `PTN_BIND` deprecated; bare `is<T>` / `alt<I>` reach static dispatch; handler classification no longer instantiates generic lambdas |
| [v0.9.4](changelog/v0.9.4.md) | `PTN_BIND` member-anchored guard names; operator sugar for `neg`, `any` and `all` |
| [v0.9.3](changelog/v0.9.3.md) | `pred(callable)` predicate pattern; `neg(p)` |
| [v0.9.2](changelog/v0.9.2.md) | `any(ps...)` and `all(ps...)` combinators |
| [v0.9.1](changelog/v0.9.1.md) | `val<V>` static literals, including C++20 floating-point values; canonical `has<...>` |

---

## Design Principles for New API

- Stateless compile-time patterns are variable templates (`ptn::is<T>`,
  `ptn::alt<I>`, `ptn::eq<V>`), not function templates that return
  default-constructed objects.
- Function forms are reserved for patterns that take runtime arguments
  or subpatterns (`ptn::eq<>(value)`, `ptn::tup(p...)`, `ptn::is<T>(p)`).
- Names are short, lowercase, and read naturally in the DSL.
- Every matching API is a name directly in `ptn::` and is written with
  the prefix, `ptn::match` and every pattern included. Only the case
  syntax, `on`, `_`, `$` and `bnd`, is also in `ptn::unqualified` for
  use without it; new APIs are not added there.
- No new macros. `PTN_ON` is the only macro meant to stay.
- C++17 is the baseline. Newer language features are optional
  improvements and never change C++17 behavior.
- New patterns work on the general matching path first. Static
  dispatch is an optimization and must not change results.
- No heap allocation, RTTI or virtual dispatch in the matching path.

## Considered and Declined

Ideas that were evaluated and intentionally rejected, kept here so
they are not re-proposed without new motivation.

- **Matching class hierarchies with `dynamic_cast`**: conflicts with the
  no-RTTI principle. Match on a `std::variant` instead.
- **Macro syntax imitating a language `match` statement**: contradicts
  the no-new-macros principle.
- **`0 >> 1` without `ptn::eq`**: not possible. C++ only allows an
  overloaded operator when at least one operand has class or
  enumeration type, so two built-in operands always use the built-in
  shift.
- **Handlers that return from the enclosing function**: a handler is a
  callable, so `return`, `break` and `continue` inside it cannot leave
  the enclosing function or loop.
- **Detecting enumerators by scanning part of a wider type** (as
  magic_enum does with its default range of -128 to 127): an
  enumerator outside the scanned range would be missed, and a match
  that does not handle it would compile as complete.
- **Guard `operator!`**: intentionally not provided; rewrite the
  comparison instead (e.g. `!(x < y)` becomes `y <= x`).
- **Member-call placeholders** (`_.size() > 3`): not expressible —
  C++ has no `operator.` overloading, so `.size()` cannot become an
  expression node. Use a guard with a lambda, `_[f]`.
- **Chained comparisons** (`1 <= _ <= 10`): breaks predicate
  semantics and produces unreadable diagnostics. Use a guard
  expression such as `_ >= 1 && _ <= 10`, or `ptn::range<L, H>` for static
  coverage.
- **`at<...>` single-member / element projection**: once `ptn::has<...>`
  takes subpatterns, `ptn::has<&Point::y>(0)` covers single-member
  projection and `ptn::tup(_, p)` covers tuple elements. Only a single
  element deep inside a long tuple gets longer, which does not justify
  another public pattern.
- **`names<N>` (position-placed name packs)**: declaring
  `auto [x, y] = names<2>;` forces users to count `N` manually, lets
  same-size declarations share underlying types and silently alias
  across guards, and cannot be declared `static` at block scope in
  C++17 for `PTN_ON`. Placing `$` / `ptn::bnd` and inline slot guards
  (`$[_ > 0]`) directly in subpattern positions, with lambdas when a
  guard or handler combines multiple bindings, covers these cases
  without adding another binding system.
- **`PTN_BIND` `Type` validation**: resolved without reflection —
  names now expand to `member_t<&Type::name>`, so member checking
  happens at declaration time (shipped in v0.9.4). `PTN_BIND`
  itself is removed in v1.0.
