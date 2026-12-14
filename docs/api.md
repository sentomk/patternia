---
hide:
  - navigation
---

# Patternia API Reference

## Overview

Patternia exposes one public matching shape:

```cpp
match(subject) | on(
  case_1,
  case_2,
  _ >> fallback
)
```

The pipeline is immediate.
There is no deferred builder stage.

---

## Match Expression {#match-expression}

### `match(subject)` {#matchsubject}

`match(subject)` creates the evaluation context for one subject value.

```cpp
int x = 7;
auto r = match(x) | on(
  lit(7) >> 1,
  _ >> 0
);
```

Rules:

- Lvalue subjects are borrowed without copying; built-in bindings
  remain const references.
- Temporary subjects and `std::move(subject)` are owned by the context.
  A non-const owned subject can be consumed by the selected handler.
- Cases are evaluated in source order.
- Matching uses first-match-wins semantics.

### Owning a subject {#owning-a-subject}

```cpp
auto task = std::make_unique<Task>();
match(std::move(task)) | on(
  $[([](const auto& p) { return p && p->ready(); })]
    >> [](std::unique_ptr<Task> p) { run(std::move(p)); },
  $ >> [](std::unique_ptr<Task> p) { defer(std::move(p)); }
);
```

Construction of the context moves `task` immediately. Patterns and
guards then observe the context's value through const references.
A rejected case leaves that value available to later cases. Only the
selected handler receives consuming bindings. The same rules apply
to structural members and variant alternatives, including nested
guards and `any`, `all`, and `neg` combinations.

The context owns its subject even if evaluation is delayed:

```cpp
auto pending = match(std::make_unique<Task>());
// The temporary is now stored in pending.
std::move(pending) | on(
  $ >> [](std::unique_ptr<Task> p) { run(std::move(p)); }
);
```

Constness is preserved. A const rvalue normally needs a copy to become
an owned subject, and its bindings remain const. Move-only mutable
callables are supported; for an owned match, a temporary or explicitly
moved `on(...)` pack also permits an `operator() &&` handler or a
move-only value on the right of `>>`. A stored lvalue case pack keeps
its handlers as lvalues for reuse.

Custom patterns retain their `bind(const Subject&)` contract. Values
materialized by a binding stay alive through the guard and handler,
and can move into the selected handler. References returned by custom
bindings retain their declared qualifiers; Patternia does not cast
away constness to consume them.

Compatibility note: this forwarding also applies to materialized
custom bindings in borrowed matches. If `bind()` returns `tuple<T>`
by value, a handler now receives `T&&`, rather than the previous
`T&`. Such handlers should accept `T`, `T&&`, or `const T&`.
Built-in borrowed bindings remain const references.

Owning match results are materialized by value before the context is
destroyed. A handler that deliberately returns a pointer, view, or
reference wrapper must still ensure that the referenced storage
outlives the result.

Owned subjects are dispatched like borrowed ones: dense literal lists
through one `switch`, `lit(...)` lists through the same compare-then-
switch selection, and variants with five or more alternatives through
a `switch` on `index()`. Other case lists, and variants with up to
four alternatives, are evaluated in source order. See
[Performance Tuning](guide/performance-tuning.md).

### `on(case1, case2, ...)` {#oncases}

`on(...)` groups the case list consumed by `match(subject)`.

```cpp
match(x) | on(
  lit(1) >> "one",
  lit(2) >> "two",
  _ >> "other"
);
```

Rules:

- The cases must cover every value of the subject. The last case can be
  `_`, `$` or `$()` without a guard, or any case that matches every value;
  see [Exhaustive matches](#exhaustive-matches) for the subjects whose
  coverage is checked without one.
- Each entry must be a `pattern >> handler` case expression.
- Unreachable wildcard/alt ordering errors are diagnosed at compile time.

With two integer operands, `0 >> 1` is C++'s built-in bit shift,
not a case expression. `on(...)` rejects its result and suggests
`lit(0) >> 1`. Use `lit(0) >> func` for a function-pointer handler
as well: C++ rejects `0 >> func` before Patternia can validate it.

### Exhaustive matches {#exhaustive-matches}

A match needs no trailing `_` when its cases cover every value of the
subject. Coverage is checked at compile time for:

| Subject | Covered when the cases include |
|---|---|
| `std::variant<Ts...>` | every alternative: `is<T>` or `alt<I>`, with or without `$(...)`, or with a subpattern that matches every value |
| `bool` | `val<true>` and `val<false>` |
| `std::optional<T>` or a supported pointer | `ptn::none` and either `ptn::some` or `ptn::some(p)` with a total subpattern |
| any subject | a last case that matches every value, such as `_`, `$`, `has<...>(_, _)` or `tup(_, _)` |

```cpp
using Shape = std::variant<Circle, Square, Triangle>;

double area(const Shape &s) {
  return match(s) | on(
    is<Circle>                  >> [](const Circle &c) { return c.area(); },
    (is<Square> || is<Triangle>) >> 0.0
  );   // complete: no `_` needed
}
```

- `any(...)` and `||` cover the union of their operands.
- A case with a guard never counts, and neither does a subpattern that
  can fail at run time, such as `lit(...)`, `_[cond]` or a plain value:
  `is<Point>(has<&Point::x>(0))` does not cover `Point`.
- An incomplete list does not compile. The diagnostic names what is
  missing as template arguments of `ptn::exhaustiveness::missing_case`,
  for example `missing_case<alternative<2, Triangle>>` or
  `missing_case<value<false>>`.
- A trailing `_` or `$` after a complete list stays allowed.
- A variant that is `valueless_by_exception()` matches no case. A match
  without a fallback then throws `std::bad_variant_access`, as
  `std::visit` does, or calls `std::abort` when exceptions are disabled.
  A match with `_` sends it to `_`.

Other subjects, such as integers, enumerations and strings, still need a
fallback.

### `on<R>(case1, case2, ...)` {#on-result}

`on<R>(...)` fixes the result type of the match to `R` instead of
deducing the common type of the handlers' results. Each handler's
result must convert implicitly to `R`; the results do not need a
common type of their own.

```cpp
enum class Action { Start, Stop };
using Transition = std::variant<Started, Stopped>;

Transition next = match(action) | on<Transition>(
  val<Action::Start> >> Started{},
  _                  >> Stopped{}
);
```

Rules:

- Every handler is checked, including handlers of cases that the
  subject can never select. A handler whose result does not convert,
  a `void` handler with a non-`void` `R`, or a conversion that needs
  an `explicit` constructor is a compile-time error.
- `on<void>(...)` discards every handler's result.
- A reference `R` must bind directly to a reference the handler
  returns (`Derived &` to `const Base &` is fine). A handler that
  returns a value, or a reference that would first be converted to a
  temporary, is rejected because the result would dangle.
- `R` is not an array, function or abstract class type.
- `on<R>` changes only the result type. It does not supply a fallback
  or make a case list exhaustive, and it does not change how cases are
  dispatched. All rules of `on(...)` still apply.

`on<R>` works with borrowed and owned subjects, with `static_on`, and
with `const` or `constexpr` case packs. `PTN_ON(...)` always deduces
the result type; write `static_on([] { return on<R>(...); })` to cache
a pack with an explicit result type.

### `pattern >> handler` {#pattern-handler}

This is the core case-expression form.

```cpp
lit(1) >> 42
is<int> >> [](int v) { return v * 2; }
$(has<&Point::x, &Point::y>) >> [](int x, int y) { return x + y; }
```

Handler forms:

- `pattern >> value`
- `pattern >> callable`
- `pattern >> expression`

Handler argument resolution:

- When a pattern binds values, the handler receives those bindings. A
  callable handler that cannot take them but can be called with no
  arguments ignores them: `$ >> [] { return 1; }` is valid.
- When a pattern binds nothing, a handler callable with no arguments is
  called with none (this keeps value handlers, `[] { ... }`, `to<T>`,
  and variadic handlers such as `[](auto &&...xs)` unchanged).
  Otherwise, a handler callable with the pattern's narrowed value
  receives it: the matched alternative for `is<T>` / `alt<I>` (also
  with non-binding subpatterns such as `is<Circle>(has<&Circle::r>)`),
  the contained value or pointee for `ptn::some`,
  and the subject itself for any other pattern (including combinators
  such as `any(is<A>, is<B>)`). Generic lambdas follow the same rule.
  Borrowed subjects pass a `const` reference; owned subjects pass an
  rvalue reference.

A value handler stores its value when the case is built and returns a
copy each time the case is selected, because the case pack can be
matched again. For integers, enums and string literals the copy is
free. For a value with an expensive copy, such as a `std::string` or a
`std::variant` holding one, store a cheap value and convert it when
the case is selected, or use a lambda:

```cpp
// Copies the stored Outcome on every fallback.
_ >> Outcome{Ignored{}}

// Stores the empty Ignored and constructs the Outcome when selected.
_ >> Ignored{} | to<Outcome>
on<Outcome>(..., _ >> Ignored{})
_ >> [] { return Outcome{Ignored{}}; }
```

See [Performance Tuning](guide/performance-tuning.md#value-handlers).

### Expression handlers

An expression on the right of `>>` is evaluated only when its case
matches and its guard passes. It uses the same bound values as a
lambda handler. Arithmetic results keep their value type; comparisons
and logical expressions return `bool`. Expression handlers return by
value, so a bare placeholder does not leak a reference to a temporary
binding.

```cpp
match(n) | on(
  $[_ > 0] >> (_ * 2 + 1),
  $        >> -_
);

constexpr auto pt = has<&Point::x, &Point::y>;
match(p) | on(
  pt($, 0) >> (_ * 2),
  _        >> 0
);
```

- `_` refers to the first bound value (or the narrowed value when the
  pattern binds nothing, such as `is<int> >> (_ * 2)` or
  `_ >> (_ + 1)`). Use `$ >> _` or `_ >> _` to return the subject.
- To combine multiple bound members, use a lambda handler. Its
  parameters receive the values in the order of the member subpatterns.
- Supported operators are `+`, `-`, `*`, `/`, `%`, unary `+` and `-`,
  comparisons, and the guard `&&` / `||` forms, with short-circuiting.
  As in guards, logical `!` is not provided.
- Parenthesize comparisons and logical expressions after `>>`, for
  example `$ >> (_ > 0)` or `$ >> (_ >= 0 && _ <= 10)`, because C++
  gives `>>` higher precedence than those operators. Binary `+` and
  `-` bind tighter than `>>`, so `$ >> _ + 1` is correct as written,
  but GCC's `-Wall` (`-Wparentheses`) suggests parentheses there;
  writing `$ >> (_ + 1)` keeps the build warning-free.
- Ordinary operands are stored by value when the case is built.
  Use a lambda for function calls or values that should be read from
  external state each time the handler runs, or pass the result on
  with [`| f`](#case-pipe).

### `to<T>` {#to}

`to<T>` is a callable that constructs a `T` from its arguments. As a
handler it receives the case's bindings, in order, and runs only when
the case is selected:

```cpp
struct Point { int x; int y; };
constexpr auto pt = has<&Point::x, &Point::y>;

match(p) | on(
  $(pt) >> to<Point>,      // Point{x, y}
  _     >> to<Point>       // Point{}
);

match(n) | on($ >> to<Celsius>);   // Celsius{n}
```

- An aggregate is initialized with braces, `T{args...}`; any other
  type with parentheses, `T(args...)`. `to<std::vector<int>>` called
  with `3` gives three elements, not one.
- `T` is a non-array, non-abstract object type without `const` or
  `volatile`.
- `to<T>` only passes the bindings on unchanged. To transform them
  first, write a lambda, or use `| to<T>` after an expression.
- `to<T>` takes whatever bindings the case has, like the lambda
  `[](auto &&...args) { return T{args...}; }`. If `T` cannot be built
  from them, that is a compile error, even when `T` has a default
  constructor: `$ >> to<std::string>` on an `int` does not give an
  empty string. Use `_ >> to<T>` for `T{}`.

### `case | f` {#case-pipe}

`p >> h | f` passes the result of handler `h` to the callable `f`,
once the case is selected. It is shorthand for a lambda that does the
same: the pattern, its bindings and the case's place in the list do
not change.

```cpp
match(n) | on(
  $[_ < 0] >> -_ | to<Celsius>,
  $        >> _ | parse | validate
);

match(std::move(job)) | on(
  $[_ == nullptr] >> to<Rejected>,
  $               >> _ | schedule      // the owned unique_ptr moves in
);

match(code) | on(
  lit(0) >> "ok" | to<std::string>,
  _      >> "error" | to<std::string>
);
```

- C++ gives `>>` higher precedence than `|`, so `| f` applies to the
  whole case: `$ >> _ * 2 | f` is `($ >> (_ * 2)) | f`.
- Any handler can come before `|`: an expression, a value, a lambda,
  `to<T>`, or another `| f`. Any callable can come after it: a
  function, a lambda, a pointer to member (`| &Point::y`) or `to<T>`.
  A pattern or a non-callable value after `|` is a compile error.
- `f` receives one value, the handler's result, and is checked
  against it at compile time even when the case is never selected. A
  `void` handler has no result to pass on.
- After a bare placeholder, such as `_` or a member name, `f`
  receives the bound value itself rather than a copy: a `const`
  reference for a borrowed subject, an rvalue for an owned one. So
  `$(is<T>) >> _ | f` costs the same as `$(is<T>) >> f`.
- `f`'s result is the case's result. An rvalue reference result is
  returned by value, since it would refer into a temporary.
- `case | f` keeps the dispatch plan and the generated code of the
  equivalent lambda, and a pack whose handlers and callables are all
  stateless is still cached as `const` by `static_on`.

There is no form for several values (`f(x, y * 2)`): write a lambda.

---

## Wildcard {#wildcard}

### `_` {#_-wildcard}

`_` is the public wildcard and fallback pattern.

```cpp
match(x) | on(
  lit(1) >> "one",
  _ >> "other"
);
```

The wildcard does not bind values by itself.

### `_[cond]` {#wildcard-guard}

`_[cond]` matches a value that satisfies `cond` and binds nothing. It is to
`_` what `$[cond]` is to `$`. `cond` is any guard: an expression over `_` or
a callable.

```cpp
match(n) | on(
  _[is_prime]   >> "prime",
  _[_ % 2 == 0] >> "even",
  _             >> "other"
);

int half = match(n) | on(_[_ % 2 == 0] >> [](int v) { return v / 2; },  // receives the value
                         _ >> 0);
```

Because it binds nothing, it tests a member or element without changing
what the handler receives:

```cpp
pt(_[is_prime], 0) >> [](const Point &p) { /* the whole Point */ },
tup(_[_ > 0], $)   >> [](int second) { /* only the second element */ },
```

- It works wherever a pattern does: top level, `any` / `all` / `neg`,
  `is<T>(...)`, `some(...)`, member and element positions.
- It is never a fallback, and never counts as coverage, like every guard.
- On an owned subject the guard only reads the value, so the selected
  handler can still take it.

---

## Literal Patterns {#literal-patterns}

### `ptn::eq<value>` and `ptn::eq<>(value)` {#eq}

Matches a value equal to the given one. The brackets say when the value
is known, as in the rest of the API (`is<T>`, `alt<I>`):

- `ptn::eq<V>`: V is a constant, such as a number, an enumerator or
  `true`. Same pattern as `val<V>`: it can complete a match on `bool`
  without `_`, and the engine can consider static dispatch.
- `ptn::eq<>(x)`: x is known at run time, or is a string. Same pattern
  as `lit(x)`.

```cpp
using namespace ptn::unqualified;

ptn::match(command) | on(
  ptn::eq<Command::Start> >> start,
  ptn::eq<>(stop_code) >> stop,
  _ >> ignore
);

ptn::match(flag) | on(
  ptn::eq<true> >> "on",
  ptn::eq<false> >> "off"
);
```

`ptn::eq<>` without a value is not a pattern, and using it as one is a
compile error that shows both forms. Both forms work with the operators
and combinators (`!ptn::eq<0>`, `ptn::eq<1> || ptn::eq<2>`) and as
subpatterns (`ptn::is<int>(ptn::eq<0>)`); a plain value in a
subpattern, as in `ptn::tup(0, _)`, keeps meaning `ptn::eq<>(0)`.

`eq` replaces `val` and `lit` (#167). Both still work, and are removed
before v1.0.

### `lit(value)`

Runtime literal match.

```cpp
match(x) | on(
  lit(5) >> 42,
  _ >> -1
);
```

### `val<value>`

Compile-time literal match.
Useful when the literal is known at compile time and the lowering engine can
consider static dispatch.

```cpp
match(x) | on(
  val<1> >> 1,
  val<2> >> 2,
  _ >> 0
);
```

### `lit_ci(value)` (deprecated)

Deprecated, removed in v1.0. Using it warns at compile time.

Runtime ASCII case-insensitive string match. It folds only `A`-`Z`, which
is rarely the comparison a program needs for text, so the comparison is left
to the caller. Use a guard with your own comparison instead:

```cpp
// Before
match(s) | on(
  lit_ci("hello") >> 1,
  _ >> 0
);

// After
bool iequals(std::string_view a, std::string_view b) {
  return a.size() == b.size()
      && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x))
               == std::tolower(static_cast<unsigned char>(y));
         });
}

match(s) | on(
  _[([](std::string_view v) { return iequals(v, "hello"); })] >> 1,
  _ >> 0
);
```

---

## Binding Patterns {#binding-patterns}

### `$` and `$(...)`

Patternia keeps binding explicit.

```cpp
$               // bind the whole subject
$(subpattern)   // bind under a subpattern
```

Examples:

```cpp
match(x) | on(
  lit(0) >> -1,
  $ >> [](int v) { return v; }
);
```

An unguarded `$` (or its equivalent `$()`) can end the case list:
it matches every value and binds the whole subject. Borrowed subjects
bind by const reference; owned subjects follow the
[ownership rules](#owning-a-subject).
An existing trailing `_` remains valid. Guarded bindings such as
`$[_ > 0]` and bindings with subpatterns such as `$(is<int>)` still
need a fallback.

```cpp
match(v) | on(
  $(is<std::string>) >> [](const std::string &s) {
    return s.size();
  },
  _ >> 0
);
```

Binding rules:

- No pattern binds implicitly.
- Handler parameters follow binding order.
- Patterns that do not bind produce zero-argument handlers.

### `ptn::bnd` and `PTN_NO_DOLLAR` {#bnd}

`ptn::bnd` is the same binding pattern as `$`, spelled in standard C++:
`ptn::bnd >> h`, `ptn::bnd[g]` and `ptn::bnd(p)` mean exactly what `$ >> h`, `$[g]`
and `$(p)` mean, and an unguarded `ptn::bnd` ends a case list like `$`.

```cpp
std::variant<int, double> v = 2.5;

ptn::match(v) | ptn::on(
  ptn::bnd(ptn::is<int>)[ptn::_ > 0] >> [](int i) { return i; },
  ptn::bnd(ptn::is<double>) >> [](double d) { return static_cast<int>(d); },
  ptn::_ >> 0
);
```

A `$` in an identifier is a compiler extension. GCC, Clang and MSVC
accept it by default, but clang warns about every use under
`-pedantic`, so `-pedantic-errors` and `-Werror` builds reject it,
and `-fno-dollars-in-identifiers` rejects it on GCC and Clang. The
warning is raised in your code, so Patternia cannot silence it.

For such builds, define `PTN_NO_DOLLAR` before including Patternia,
for example with `-DPTN_NO_DOLLAR`, and write `ptn::bnd`. The headers then
declare no `$` identifier.

```cmake
target_compile_definitions(your_target PRIVATE PTN_NO_DOLLAR)
```

Without the switch both spellings are available and refer to the same
object.

---

## Guard Attachment {#guard-attachment}

### `pattern[guard]`

Attach a guard to a binding pattern with `pattern[guard]`.

```cpp
match(x) | on(
  $[_ > 0 && _ < 10] >> "small",
  _ >> "other"
);
```

Guard evaluation order:

1. Match the pattern.
2. Bind values.
3. Evaluate the guard.
4. Invoke the handler if the guard passes.

A guard failure only rejects the current case.

---

## Guard Helpers {#guard-helpers}

### `_`

Placeholder alias for a single bound value.

```cpp
$[_ > 5]
```

Use `_` when one binding is enough and the predicate reads clearly without an
explicit name.

### Structured-binding member names (deprecated) {#structured-binding-member-names}

Decomposing a `has<...>` pattern, as in `auto [x, y] = pt;`, is deprecated
and will be removed in v1.0. The declaration warns even if the
names are unused. Use [member subpatterns](#has-subpatterns) to test or
bind each field where it is listed.

### `PTN_BIND(Type, names...)` (deprecated)

Member placeholders declared by `PTN_BIND` are deprecated and will be
removed in v1.0. Referencing a declared name triggers the warning.
Both ways of declaring placeholders use the same migration:

```cpp
constexpr auto pt = has<&Point::x, &Point::y>;

// Before: choose either declaration for the old cases.
PTN_BIND(Point, x, y);
// or: auto [x, y] = pt;

match(p) | on(
  pt[x == 0 && y == 0] >> 0,
  $(pt)[x == y]        >> (x + y),
  _                    >> -1
);

// After
match(p) | on(
  pt(0, 0) >> 0,
  pt($, $)[([](int x, int y) { return x == y; })] >>
      [](int x, int y) { return x + y; },
  _ >> -1
);
```

Use a literal for an exact value and `_` to ignore a field. Write a
single-field guard at its slot, such as `pt($[_ > 0], _)`. A lambda guard
or handler receives the `$` bindings from left to right.

#### Scope and cached matchers

Member subpatterns work inside `PTN_ON` in C++17. Write the pattern
inline or give a function-local pattern static storage so the macro's
captureless lambda can use it.

### `rng(lo, hi, mode)` (deprecated)

Deprecated, removed in v1.0, together with its mode tags
`pat::mod::closed`, `open`, `open_closed` and `closed_open`. Using any of them
warns at compile time.

`rng` was a range helper for single-bound-value guards. Write the comparison
as a guard expression instead:

| Before | After |
|---|---|
| `$[rng(0, 10)]` | `$[_ >= 0 && _ <= 10]` |
| `$[rng(0, 10, pat::mod::open)]` | `$[_ > 0 && _ < 10]` |
| `$[rng(0, 10, pat::mod::open_closed)]` | `$[_ > 0 && _ <= 10]` |
| `$[rng(0, 10, pat::mod::closed_open)]` | `$[_ >= 0 && _ < 10]` |
| `$ >> rng(0, 10)` | `$ >> (_ >= 0 && _ <= 10)` |

A guard does not count as coverage for exhaustiveness checking. For a static
interval that does, the roadmap plans `range<L, H>`.

Use a callable for domain logic involving several bound values.

### Migration from positional guard APIs

Use `_` for one bound value and a lambda for comparisons across members. The former `__`, `_0`, `arg<N>`,
`PTN_LET`, and `PTN_WHERE` spellings have been removed rather than retained as aliases.

```cpp
// Single value
$[_ > 0]

// Multiple structural members
constexpr auto pt = has<&Point::x, &Point::y>;
pt($, $)[([](int x, int y) { return x < y; })]
```

---

## Structural Matching {#structural-matching}

### `has<&T::member...>`

`has<>` describes structure.
Wrap it with `$(...)` to extract values.

```cpp
struct Point {
  int x;
  int y;
};

match(p) | on(
  $(has<&Point::x, &Point::y>) >> [](int x, int y) {
    return x + y;
  },
  _ >> 0
);
```

Properties:

- Member order is explicit and stable.
- Unlisted members are ignored.
- Validation happens at compile time.

### `has<&T::member...>(p...)` (experimental) {#has-subpatterns}

Calling a `has<...>` pattern with one subpattern per listed member matches
each member against its subpattern, in the order listed. A plain value is
treated as `lit(value)`, and `_` accepts any value:

```cpp
constexpr auto pt = has<&Point::x, &Point::y>;

match(p) | on(
  pt(0, 0)          >> "origin",
  pt(_, 0)          >> "on x axis",
  has<&Point::y>(0) >> "on x axis",   // same as the case above
  _                 >> "elsewhere"
);
```

`$` (or `ptn::bnd`) at a subpattern position binds the member there. Handlers
receive the bindings left to right, in the order they are written. A
condition on one member attaches at its slot as `$[...]`; a guard that
combines several bindings is a lambda:

```cpp
match(p) | on(
  pt($[_ > 0], 0)                                 >> "positive x axis",
  pt($, $)[([](int x, int y) { return x == y; })] >> "diagonal",
  _                                               >> "elsewhere"
);

int doubled_x = match(p) | on(pt($, 0) >> [](int x) { return x * 2; }, _ >> 0);
```

A lambda guard needs the extra parentheses: C++ reads `[[` as the start of
an attribute.

Subpatterns nest to any depth and may be any pattern, including `is<T>`,
`any`, `neg` and `pred`:

```cpp
constexpr auto order = has<&Order::sku, &Order::qty, &Order::unit>;

match(e) | on(
  is<Order>(order(_, 0, _))          >> 0,
  is<Order>(order(_, $[_ > 100], $)) >> [](int q, int u) { return q * u * 9 / 10; },
  is<Order>(order(_, $, $))          >> [](int q, int u) { return q * u; },
  _                                  >> 0
);

match(line) | on(
  has<&Line::a, &Line::b>(pt($, _), pt(_, $)) >> [](int ax, int by) { return ax + by; },
  _                                            >> 0
);
```

Properties:

- One subpattern per listed member; a different count is a compile error.
  `_ign` slots are not accepted: write `_` for a member that may hold any
  value.
- A case whose subpatterns bind nothing passes its handler the subject, as
  for any non-binding pattern: `pt(_, 0) >> [](const Point &p) { ... }`.
- `$(pt(...))` binds the whole subject first, then the subpatterns'
  bindings: `$(pt($, 5)) >> [](const Point &p, int x) { ... }`.
- For an owned subject (`match(std::move(x))`), `$` passes each member as an
  rvalue, so a handler can take a move-only member by value. A subpattern or
  guard that fails consumes nothing, and later cases see the subject intact.
- This form is experimental: its syntax may still change before v1.0
  freezes it.

---

## Variant Matching {#variant-matching}

### `is<T>`

Type-based `std::variant` match.

```cpp
match(v) | on(
  is<int> >> "int",
  is<std::string> >> [](const std::string &s) {
    return "str:" + s;
  },
  _ >> [] { return std::string("other"); }
);
```

### `alt<I>`

Index-based `std::variant` match.

```cpp
match(v) | on(
  alt<0> >> "first",
  alt<1> >> [](const std::string &s) {
    return "second:" + s;
  },
  _ >> "other"
);
```

Rules:

- `is<T>` requires `T` to appear exactly once.
- `alt<I>` requires `I` to be in range.
- A handler taking one argument on `is<T>` or `alt<I>` receives the
  matched alternative directly without `$(...)`. Use `$(is<T>)` or
  `$(alt<I>)` when attaching a guard (`$(is<int>)[_ > 0]`), or put `$`
  on a nested `has<...>` to bind its members (`is<T>($(has<...>))`).
  See [member subpatterns](#has-subpatterns).
- `is<T>(p)` and `alt<I>(p)` also match the alternative against `p`. A plain
  value is treated as `lit(value)`: `is<int>(0)`, `alt<1>("hi")`.

---

## Optional and pointer matching {#some-none}

`ptn::none` matches an empty optional or a null pointer. `ptn::some` matches the
present state. `ptn::some(p)` also matches the contained value against `p`
and forwards its bindings. A plain value in that position is a literal.

```cpp
int classify(const std::optional<int> &value) {
  return ptn::match(value) | ptn::on(
    ptn::some(0)                       >> 0,
    ptn::some(ptn::bnd[ptn::_ < 0])    >> -1,
    ptn::some                          >> [](int n) { return n; },
    ptn::none                          >> -2
  );
}
```

The two states cover the whole subject. A guarded or partial case such
as `ptn::some(0)` can reject a present value, so it still needs another
case for that state. An engaged `std::optional<int *>` containing a
null pointer matches `ptn::some(ptn::none)`.

Supported subjects are `std::optional<T>`, raw object pointers, and
single-object `std::unique_ptr` and `std::shared_ptr`. A borrowed
optional exposes its value by const reference. Matching an owned
optional lets the selected handler move its value, including through
`ptn::some(ptn::bnd)`. All supported pointers expose their pointee by const
reference, including when the pointer itself is passed as an rvalue.

---

## Tuple matching {#tuple-matching}

### `ptn::tup(p...)` (experimental) {#tup}

`ptn::tup(p...)` matches a tuple-like subject element by element: each
element against the subpattern at its position. A plain value is a literal,
and `ptn::_` accepts any value.

```cpp
const char *fizzbuzz(int i) {
  return ptn::match(std::pair{i % 3, i % 5}) | ptn::on(
    ptn::tup(0, 0)         >> "fizzbuzz",
    ptn::tup(0, ptn::_)    >> "fizz",
    ptn::tup(ptn::_, 0)    >> "buzz",
    ptn::tup(ptn::_, ptn::_) >> "number"
  );   // complete: the last case matches every pair
}
```

`ptn::bnd` (or `$`) at a position binds that element. Handlers receive the
bindings left to right; a guard on one element attaches at its slot:

```cpp
ptn::match(entry) | ptn::on(
  ptn::tup(0, ptn::_)                   >> "no key",
  ptn::tup(ptn::bnd[ptn::_ > 0], ptn::bnd) >> [](int key, const std::string &value) { /* ... */ },
  ptn::_                                >> "other"
);
```

- Tuple-like subjects are `std::tuple`, `std::pair`, `std::array`, and any
  type that supports structured bindings through `std::tuple_size` and
  `get<I>`, as a member or found by argument-dependent lookup.
- `ptn::tup` takes one subpattern per element; a different count, or a
  subject that is not tuple-like, is a compile error. Use
  [`has<...>(p...)`](#has-subpatterns) for the members of a struct.
- Subpatterns nest: `ptn::tup(ptn::is<int>(ptn::bnd), ptn::some(ptn::bnd))`.
- A case whose subpatterns bind nothing passes its handler the subject.
- For an owned subject (`match(std::move(t))`), `ptn::bnd` passes each
  element as an rvalue, so a handler can take a move-only element by value.
  A subpattern or guard that fails consumes nothing.
- `ptn::tup` matches every value, and so completes a match as its last case,
  when each of its subpatterns does, such as `ptn::tup(ptn::_, ptn::bnd)`.
  Coverage across several cases, such as `tup(0, _)` with `tup(_, 0)`, is
  not analysed yet.

This form is experimental until v1.0. Matching several subjects at once,
`match(a, b, ...)`, follows.

---

## Predicate Pattern {#predicate-pattern}

### `pred(f)` (deprecated) {#pred}

Deprecated, removed in v1.0. Using it warns at compile time.
[`_[f]`](#wildcard-guard) matches the same values and also binds nothing:

| Before | After |
|---|---|
| `pred(is_even)` | `_[is_even]` |
| `pred([](int v) { return v > 0; })` | `_[_ > 0]` or `_[([](int v) { return v > 0; })]` |
| `pt(pred(is_prime), 0)` | `pt(_[is_prime], 0)` |
| `any(pred(f), 0)`, `!pred(f)` | `any(_[f], 0)`, `!_[f]` |
| `$(pred(f))` | `$[f]` |

A lambda inside `_[...]` needs its own parentheses, since C++ reads `[[` as
the start of an attribute.

Matches when `f(subject)` returns a value that converts to `true`.

```cpp
constexpr auto even = pred([](int v) { return v % 2 == 0; });

match(x) | on(
  even >> "even",
  _ >> "odd"
);
```

Properties:

- Non-binding. A handler that takes no arguments is called with none; a
  handler that takes the value receives it, as for any non-binding pattern:
  `even >> [](int v) { return v / 2; }`. Use `$(pred(f))` to bind the value
  explicitly.
- `f` is called during matching, with the value at the pattern's position:
  the subject, or the alternative or member when `pred` is nested, as in
  `is<Circle>(pred([](const Circle &c) { return c.r > 0; }))`.
- `f` receives the value as a `const` lvalue, so it takes it by `const`
  reference or by copy. This also holds for an owned subject
  (`match(std::move(x))`): `pred` never moves from it, and a failed match
  leaves it available for later cases.
- `pred(f)` matches the same values as [`_[f]`](#wildcard-guard), which also
  binds nothing. Guards work inside `any`, `all` and `neg` and at nested
  positions too: `any($[_ > 0], 0)`, `!_[is_prime]`.

---

## Pattern Combinators {#pattern-combinators}

### `any(ps...)`

Matches when at least one sub-pattern matches (OR semantics). Short-circuits
on the first matching sub-pattern.

```cpp
match(x) | on(
  any(val<1>, val<2>, val<3>) >> "1, 2, or 3",
  _ >> "other"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Sub-patterns are evaluated left-to-right; evaluation stops at the first
  match.
- Requires at least one sub-pattern. Each argument is a pattern or a plain
  value (arithmetic, enumeration or string), which is treated as
  `lit(value)`: `any('a', 'e', 'i')`.
- Operator sugar: `(a || b)` is equivalent to `any(a, b)`, and `b` may be a
  plain value: `(lit(' ') || '\n')`. Note that `>>` binds tighter than
  `||`, so parenthesize: `(lit(1) || 2) >> handler`.

### `all(ps...)`

Matches only when every sub-pattern matches (AND semantics). Short-circuits
on the first mismatch.

```cpp
match(x) | on(
  all(any(val<1>, val<2>), val<2>) >> "2",
  _ >> "other"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Sub-patterns are evaluated left-to-right; evaluation stops at the first
  mismatch.
- Requires at least one sub-pattern. Each argument is a pattern or a plain
  value, which is treated as `lit(value)`: `all(neg(0), neg(1))`.
- Operator sugar: `(a && b)` is equivalent to `all(a, b)`, and `b` may be a
  plain value. Note that `>>` binds tighter than `&&`, so parenthesize:
  `(p && q) >> handler`.

### `neg(p)`

Negates the match result of a sub-pattern. `neg(p)` matches when `p` does
not match, and vice versa.

```cpp
match(x) | on(
  neg(val<0>) >> "non-zero",
  _ >> "zero"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Accepts exactly one sub-pattern (no zero- or multi-argument form). A plain
  value is treated as `lit(value)`: `neg(0)`.
- `neg(neg(p))` restores the original match behavior (double negation cancels).
- Operator sugar: `!p` is equivalent to `neg(p)` and needs no parentheses:
  `!val<200> >> "error"`.

The pattern-level operators need a pattern on the left, and a pattern or a
plain value on the right, so they never collide with the guard-level `&&` /
`||` (which keep their `pred_and` / `pred_or` meaning inside `[...]`
guards).

A `bool` on the right is a plain value like any other: it is compared with
the subject, not tested as a condition. `(neg(0) && flag)` is
`all(neg(0), lit(flag))`, so it matches a subject equal to `flag`, not every
non-zero subject while `flag` is true. Use a guard to test a condition.

---

## Cached Case Packs {#cached-case-packs}

### `static_on(...)`

Cache a stateless `on(...)` factory.

```cpp
match(x) | static_on([] {
  return on(
    val<1> >> 1,
    val<2> >> 2,
    _ >> 0
  );
});
```

The cases are built on the first call and cached in a static. When
no handler keeps state (a captureless lambda, a constant such as
`>> 1`, or an expression such as `>> _ + 1`), the cache is `const`,
so the compiler can treat the cases as constants. `static_on` then
returns a `const` reference. A handler with state, such as a function
object with a counter, keeps a mutable cache, and its state persists
between calls.

### `PTN_ON(...)`

Convenience macro over `static_on(...)`, with the same caching rules.

```cpp
match(x) | PTN_ON(
  val<1> >> 1,
  val<2> >> 2,
  _ >> 0
);
```

The factory must be stateless. When the cases can be evaluated at
compile time, the cache is initialized as a constant and needs no
initialization guard.

### Constant case packs

A case pack may also be `const` or `constexpr` and reused across
matches:

```cpp
constexpr auto classify = on(val<1> >> 1, val<2> >> 2, _ >> 0);

int a = match(x) | classify;
int b = match(compute()) | classify;
```

Handlers of a `const` case pack are called through a `const`
reference.

---

## Namespace Summary {#namespace-summary}

The public surface is available through `namespace ptn`, plus the macros listed
below:

- `ptn::match`
- `ptn::on`, `ptn::on<R>`
- `ptn::to<T>`, `case | f`
- `ptn::eq<V>`, `ptn::eq<>(x)`
- `ptn::lit`, `ptn::val`, `ptn::lit_ci` (deprecated)
- `ptn::$`, `ptn::bnd`
- `ptn::_`, `ptn::rng` (deprecated)
- `ptn::has` (structured-binding member names deprecated)
- `ptn::is`, `ptn::alt`
- `ptn::some`, `ptn::none`
- `ptn::tup` (experimental)
- `ptn::pred` (deprecated)
- `ptn::any`, `ptn::all`, `ptn::neg`
- `PTN_ON` (macro)
- `PTN_BIND` (deprecated compatibility macro)

Use the names above directly under `ptn`. The pattern implementations,
matching engine and metaprogramming helpers live under `ptn::detail`.
Custom patterns can still specialize `ptn::pat::base::binding_args` and
`narrowed_subject`. The deprecated range mode tags remain available
under `ptn::pat::mod` until v1.0.

Configuration switch, defined by the user before including Patternia:

- `PTN_NO_DOLLAR`: leave out `$`; see [`ptn::bnd`](#bnd).

### `ptn::unqualified` {#unqualified}

Write `ptn::match` and every pattern with the `ptn::` prefix, and
import only the case syntax without it:

```cpp
using namespace ptn::unqualified;   // on, _, $, bnd

int sign(int n) {
  return ptn::match(n)
         | on(ptn::val<0> >> 0,
              $[_ > 0] >> [](int v) { return v; },
              _ >> -1);
}
```

`ptn::unqualified` holds `on` (with `on<R>`), `_`, `$` and `bnd`, the
same entities as in `ptn`. Without `$` under `PTN_NO_DOLLAR`, it still
holds `bnd`. Operators such as `>>`, `||` and `!` need no import.

The prefix protects the other names. Under `using namespace ptn;`, a
local variable or parameter named `val`, `is` or `tup` hides the
pattern, and the code fails to parse:

```cpp
using namespace ptn;
int run(int val) {
  return match(val) | on(val<1> >> 10, _ >> 0);   // error: expected primary-expression
}
```

An unqualified `match(t)` also looks in the namespace of `t`'s type,
with or without a using-directive. A `match` function there, common
in parser and regex code, can be chosen instead of Patternia's:

```cpp
namespace lex { struct Token { int kind; }; bool match(const Token &); }

int f(const lex::Token &t) {
  return match(t) | on(_ >> 7);   // calls lex::match; error: no match for 'operator|'
}
```

`ptn::match(t)` is never affected.

The names in `ptn::unqualified` are short symbols or are found only
through Patternia's own types, so these clashes do not reach them, with
one exception: from C++26, `_` can name a variable that is meant to be
unused, such as `auto _ = std::lock_guard(m);`. In a scope with such a
variable, `_` is ambiguous or hidden; write `ptn::_` there.

`using namespace ptn;` keeps working.

---

## Minimal Example

```cpp
#include <ptn/patternia.hpp>

int main() {
  using namespace ptn;

  int x = 2;
  int r = match(x) | on(
    lit(1) >> 10,
    lit(2) >> 20,
    _ >> 0
  );

  return r == 20 ? 0 : 1;
}
```
