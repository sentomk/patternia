---
hide:
  - navigation
---

# Patternia API Reference

## Overview

Patternia exposes one public matching shape:

```cpp
ptn::match(subject) | on(
  case_1,
  case_2,
  _ >> fallback
)
```

The pipeline is immediate.
There is no deferred builder stage.

The examples write `ptn::match` and every pattern with the `ptn::`
prefix, and assume `using namespace ptn::unqualified;` for `on`, `_`,
`$` and `bnd`; see [`ptn::unqualified`](#unqualified).

---

## Match Expression {#match-expression}

### `ptn::match(subject)` {#matchsubject}

`ptn::match(subject)` creates the evaluation context for one subject value.

```cpp
int x = 7;
auto r = ptn::match(x) | on(
  ptn::eq<7> >> 1,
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
ptn::match(std::move(task)) | on(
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
guards and `ptn::any`, `ptn::all`, and `ptn::neg` combinations.

The context owns its subject even if evaluation is delayed:

```cpp
auto pending = ptn::match(std::make_unique<Task>());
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

Owning match results are materialized by value before the context is
destroyed. A handler that deliberately returns a pointer, view, or
reference wrapper must still ensure that the referenced storage
outlives the result.

Owned subjects are dispatched like borrowed ones: dense literal lists
through one `switch`, `ptn::eq<>(...)` lists through the same compare-then-
switch selection, and variants with five or more alternatives through
a `switch` on `index()`. Other case lists, and variants with up to
four alternatives, are evaluated in source order. See
[Performance Tuning](guide/performance-tuning.md).

### `ptn::match(a, b, ...)` (experimental) {#match-multiple}

Matches several subjects together. Each case gives one subpattern per
subject with [`ptn::tup(...)`](#tup):

```cpp
const char *fizzbuzz(int i) {
  return ptn::match(i % 3, i % 5) | on(
    ptn::tup(0, 0) >> "fizzbuzz",
    ptn::tup(0, _) >> "fizz",
    ptn::tup(_, 0) >> "buzz",
    _              >> "number"
  );
}
```

- The subjects form one `std::tuple`, so everything `ptn::tup` supports
  applies: bindings, guards, nested patterns and `ptn::match<R>`. A `_`
  case or a whole-value handler receives that tuple.
- Each subject keeps its own ownership. An lvalue is borrowed and bound
  as `const T &`. An rvalue is owned, so a move-only value can move into
  the selected handler, and a case that fails moves nothing.
- With one argument, `ptn::match(x)` matches `x` itself: a tuple
  subject is not unpacked.
- The cases need no `_` when together they cover every combination of
  the subjects' values; see [Exhaustive matches](#exhaustive-matches).

### `on(case1, case2, ...)` {#oncases}

`on(...)` groups the case list consumed by `ptn::match(subject)`.

```cpp
ptn::match(x) | on(
  ptn::eq<1> >> "one",
  ptn::eq<2> >> "two",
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
writing the constant as a pattern: `ptn::eq<0> >> 1`. Write
`ptn::eq<0> >> func` for a function-pointer handler as well: C++
rejects `0 >> func` before Patternia can validate it.

### Exhaustive matches {#exhaustive-matches}

A match needs no trailing `_` when its cases cover every value of the
subject. Coverage is checked at compile time for:

| Subject | Covered when the cases include |
|---|---|
| `std::variant<Ts...>` | every alternative: `ptn::is<T>` or `ptn::alt<I>`, with or without `$(...)`, or with subpatterns that together cover its values |
| `bool` | `ptn::eq<true>` and `ptn::eq<false>` |
| an enumeration with a one-byte underlying type | `ptn::eq<E::x>` for every distinct enumerator value |
| an integer in [`on<ptn::within<L, H>>`](#on-within) | `ptn::eq<V>` and `ptn::range<A, B>` cases that together cover `[L, H)` |
| `std::optional<T>` or a supported pointer | `ptn::none` and `ptn::some`, or `ptn::some(p)` cases that together cover the value |
| a tuple-like subject, such as `ptn::match(a, b)` | every combination of its elements' values, with `ptn::tup(...)` cases |
| any subject | a last case that matches every value, such as `_`, `$`, `ptn::has<...>(_, _)` or `ptn::tup(_, _)` |

```cpp
using Shape = std::variant<Circle, Square, Triangle>;

double area(const Shape &s) {
  return ptn::match(s) | on(
    ptn::is<Circle>                        >> [](const Circle &c) { return c.area(); },
    (ptn::is<Square> || ptn::is<Triangle>) >> 0.0
  );   // complete: no `_` needed
}
```

- `ptn::any(...)` and `||` cover the union of their operands.
- Subpatterns split a value across cases when its type is itself checked
  above, so `ptn::some(ptn::eq<true>)`, `ptn::some(ptn::eq<false>)` and
  `ptn::none` cover `std::optional<bool>`, and `ptn::is<Light>(ptn::eq<Light::Red>)`
  and `ptn::is<Light>(ptn::eq<Light::Amber> || ptn::eq<Light::Green>)` cover
  the `Light` alternative. This nests through variants, optionals and
  tuples, up to 64 values in all; past that, or for a value of another
  type, the subpattern has to match every value.
- A case with a guard never counts, and neither does a subpattern that
  can fail at run time, such as `ptn::eq<>(...)`, `_[cond]` or a plain value:
  `ptn::is<Point>(ptn::has<&Point::x>(0))` does not cover `Point`.
- An incomplete list does not compile. The diagnostic names what is
  missing as the template arguments of `missing_case`, for example
  `missing_case<alternative<2, Triangle>>` (the alternative's index and
  type), `missing_case<value<false>>`, or, for part of a value,
  `alternative<0, Light, value<Light::Red>>` and
  `some<value<false>>`. These types belong to the
  implementation, in `ptn::detail`; code never names them.
- A trailing `_` or `$` after a complete list stays allowed.
- On the same subjects, a case that the cases before it already cover
  can never be selected and does not compile. The diagnostic names its
  position, counted from 1, as `redundant_case<2>`:

  ```cpp
  ptn::match(v) | on(
    ptn::is<int> >> 1,
    ptn::is<int>(0) >> 2,   // redundant_case<2>: is<int> matched every int
    _ >> 3
  );
  ```

  A guard covers nothing, so a guarded case leaves later ones
  reachable: `ptn::is<int>($[_ > 0])` followed by `ptn::is<int>` is fine.
- A variant that is `valueless_by_exception()` matches no case. A match
  without a fallback then throws `std::bad_variant_access`, as
  `std::visit` does, or calls `std::abort` when exceptions are disabled.
  A match with `_` sends it to `_`.
- An enumeration value that is no enumerator, such as
  `static_cast<Coin>(7)`, matches no case of a complete enumeration
  match either. It throws `ptn::bad_domain`, derived from
  `std::out_of_range`, or calls `std::abort` without exceptions. Match
  flag-style enumerations, whose combined values are no enumerators,
  with `_`.

Other subjects, such as integers outside `on<ptn::within<L, H>>`, wider
enumerations and strings, still need a fallback.

For a tuple-like subject, each element above contributes its values,
and an element of another type, such as `int`, counts as one value
that only a pattern matching everything covers. `ptn::tup(p, q)` covers
a combination when `p` and `q` cover their parts:

```cpp
int wait(Light l, std::optional<int> delay) {
  return ptn::match(l, delay) | on(
    ptn::tup(ptn::eq<Light::Green>, _) >> 0,
    ptn::tup(_, ptn::none)             >> -1,
    ptn::tup(_, ptn::some($))          >> [](int d) { return d; }
  );   // complete: every (Light, empty or present) pair is covered
}
```

- A missing combination is named as `missing_case<tup<value<false>,
  value<Light::Red>>>`, with `any_value` for an unchecked element. Over
  64 combinations, nothing is checked and the match needs `_`.
- When no case matches at run time, the element at fault throws as it
  would alone: `std::bad_variant_access` or `ptn::bad_domain`. So does
  a value inside an alternative or an optional.

The enumerators of a one-byte enumeration are found at compile time: a
template argument that is an enumerator prints as its name, so each of
the 256 values of the underlying type is tried. Enumerators sharing a
value count once, so a second case for an alias is redundant. If a
compiler prints names in a form Patternia does not recognize, no
enumeration is checked and such matches need `_`; the check never
reports a match as complete when it is not. GCC, Clang, MSVC and
clang-cl are verified.

### `on<E>(cases...)` {#on-domain}

Matches within the domain of an enumeration `E` with a one-byte
underlying type. The subject is an `E` or an integer, such as a code
read from a file. It must be an enumerator of `E`; the cases then match
it as an `E`, so the list can be complete without `_`:

```cpp
enum class Status : std::uint8_t { Ok = 0, Retry = 10, Failed = 100 };

int classify(long code) {
  return ptn::match(code) | on<Status>(
    ptn::eq<Status::Ok>     >> 1,
    ptn::eq<Status::Retry>  >> 2,
    ptn::eq<Status::Failed> >> 3
  );
}
```

- The domain is the set of enumerator values, `{0, 10, 100}` here, not
  the interval `[0, 101)`.
- An integer is compared by value before it is converted, so one that
  would wrap into the underlying type, such as `266` for `10`, is outside
  the domain.
- A value outside the domain throws `ptn::bad_domain`, or calls
  `std::abort` without exceptions, before any case runs. This holds even
  when the list has `_`: `_` covers the domain, not values outside it.
- `on<D>` with a type that is neither an enumeration nor
  [`ptn::within<L, H>`](#on-within) is a compile error. For an explicit
  result type, write [`ptn::match<R>(subject)`](#match-result).

### `on<ptn::within<L, H>>(cases...)` {#on-within}

Matches an integer subject within the half-open interval `[L, H)`. The
cases see the subject as it is, with its own type, and the list can be
complete without `_` when its cases cover the interval:

```cpp
const char *grade(int score) {
  return ptn::match(score) | on<ptn::within<0, 101>>(
    ptn::range<0, 60>   >> "retry",
    ptn::range<60, 101> >> "pass"
  );   // complete: every score in [0, 101) is covered
}
```

- `L` and `H` are integers of one type, with `L < H`. The subject is any
  integer type and is compared by value, so `4294967295u` is not `-1`
  and a `long long` does not wrap into the interval.
- [`ptn::eq<V>`](#eq) covers `V`, [`ptn::range<A, B>`](#range) covers
  `[A, B)`, and `ptn::any(...)` / `||` cover their union. Coverage works
  on the intervals the cases name, never one value at a time, so wide
  domains cost no more than narrow ones.
- An incomplete list names the integers no case covers:
  `missing_case<value<60>, range<90, 101>>` for 60 and `[90, 101)`. A
  case whose values the cases before it already cover is a
  `redundant_case`, and so is one that matches no value of the domain.
- A value outside `[L, H)` throws `ptn::bad_domain`, or calls
  `std::abort` without exceptions, before any case runs, as for
  [`on<E>`](#on-domain), even when the list has `_`.

### `ptn::match<R>(subject)` {#match-result}

`ptn::match<R>(subject)` fixes the result type of the match to `R`
instead of deducing the common type of the handlers' results, as
`std::visit<R>` does. Each handler's
result must convert implicitly to `R`; the results do not need a
common type of their own.

```cpp
enum class Action { Start, Stop };
using Transition = std::variant<Started, Stopped>;

Transition next = ptn::match<Transition>(action) | on(
  ptn::eq<Action::Start> >> Started{},
  _                      >> Stopped{}
);
```

Rules:

- Every handler is checked, including handlers of cases that the
  subject can never select. A handler whose result does not convert,
  a `void` handler with a non-`void` `R`, or a conversion that needs
  an `explicit` constructor is a compile-time error.
- `ptn::match<void>(subject)` discards every handler's result.
- A reference `R` must bind directly to a reference the handler
  returns (`Derived &` to `const Base &` is fine). A handler that
  returns a value, or a reference that would first be converted to a
  temporary, is rejected because the result would dangle.
- `R` is not an array, function or abstract class type.
- `R` changes only the result type. It does not supply a fallback or
  make a case list exhaustive, and it does not change how cases are
  dispatched. All rules of `on(...)` still apply.

The result type belongs to the match, not to the case pack, so one
stored `on(...)` pack, `ptn::static_on` or `PTN_ON(...)` works with any
`ptn::match<R>`, on borrowed and owned subjects alike.

`on<R>(...)`, which set the result type before v1.0, is a compile
error that points to `ptn::match<R>`; [`on<E>`](#on-domain) names the
domain of the subject's values instead.

### `pattern >> handler` {#pattern-handler}

This is the core case-expression form.

```cpp
ptn::eq<1> >> 42
ptn::is<int> >> [](int v) { return v * 2; }
$(ptn::has<&Point::x, &Point::y>) >> [](int x, int y) { return x + y; }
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
  called with none (this keeps value handlers, `[] { ... }`, `ptn::to<T>`,
  and variadic handlers such as `[](auto &&...xs)` unchanged).
  Otherwise, a handler callable with the pattern's narrowed value
  receives it: the matched alternative for `ptn::is<T>` / `ptn::alt<I>` (also
  with non-binding subpatterns such as `ptn::is<Circle>(ptn::has<&Circle::r>)`),
  the contained value or pointee for `ptn::some`,
  and the subject itself for any other pattern (including combinators
  such as `ptn::any(ptn::is<A>, ptn::is<B>)`). Generic lambdas follow the same rule.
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
_ >> Ignored{} | ptn::to<Outcome>
ptn::match<Outcome>(e) | on(..., _ >> Ignored{})
_ >> [] { return Outcome{Ignored{}}; }
```

See [Performance Tuning](guide/performance-tuning.md#value-handlers).

As the standard algorithms may copy the function objects passed to
them, Patternia may call a handler or guard on a copy. It does so for a
small, trivially copyable callable whose call operator is `const` and
that returns nothing, a number or an enumerator, such as a lambda that
captures by reference: a call that is not inlined then does not keep
the whole case pack in memory. Such a callable must not change its own
state through a `mutable` member. A `mutable` lambda, whose call
operator is not `const`, is always called in place and keeps its state.

### Expression handlers

An expression on the right of `>>` is evaluated only when its case
matches and its guard passes. It uses the same bound values as a
lambda handler. Arithmetic results keep their value type; comparisons
and logical expressions return `bool`. Expression handlers return by
value, so a bare placeholder does not leak a reference to a temporary
binding.

```cpp
ptn::match(n) | on(
  $[_ > 0] >> (_ * 2 + 1),
  $        >> -_
);

constexpr auto pt = ptn::has<&Point::x, &Point::y>;
ptn::match(p) | on(
  pt($, 0) >> (_ * 2),
  _        >> 0
);
```

- `_` refers to the first bound value (or the narrowed value when the
  pattern binds nothing, such as `ptn::is<int> >> (_ * 2)` or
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

### `ptn::to<T>` {#to}

`ptn::to<T>` is a callable that constructs a `T` from its arguments. As a
handler it receives the case's bindings, in order, and runs only when
the case is selected:

```cpp
struct Point { int x; int y; };
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

ptn::match(p) | on(
  $(pt) >> ptn::to<Point>,      // Point{x, y}
  _     >> ptn::to<Point>       // Point{}
);

ptn::match(n) | on($ >> ptn::to<Celsius>);   // Celsius{n}
```

- An aggregate is initialized with braces, `T{args...}`; any other
  type with parentheses, `T(args...)`. `ptn::to<std::vector<int>>` called
  with `3` gives three elements, not one.
- `T` is a non-array, non-abstract object type without `const` or
  `volatile`.
- `ptn::to<T>` only passes the bindings on unchanged. To transform them
  first, write a lambda, or use `| ptn::to<T>` after an expression.
- `ptn::to<T>` takes whatever bindings the case has, like the lambda
  `[](auto &&...args) { return T{args...}; }`. If `T` cannot be built
  from them, that is a compile error, even when `T` has a default
  constructor: `$ >> ptn::to<std::string>` on an `int` does not give an
  empty string. Use `_ >> ptn::to<T>` for `T{}`.

### `case | f` {#case-pipe}

`p >> h | f` passes the result of handler `h` to the callable `f`,
once the case is selected. It is shorthand for a lambda that does the
same: the pattern, its bindings and the case's place in the list do
not change.

```cpp
ptn::match(n) | on(
  $[_ < 0] >> -_ | ptn::to<Celsius>,
  $        >> _ | parse | validate
);

ptn::match(std::move(job)) | on(
  $[_ == nullptr] >> ptn::to<Rejected>,
  $               >> _ | schedule      // the owned unique_ptr moves in
);

ptn::match(code) | on(
  ptn::eq<0> >> "ok" | ptn::to<std::string>,
  _          >> "error" | ptn::to<std::string>
);
```

- C++ gives `>>` higher precedence than `|`, so `| f` applies to the
  whole case: `$ >> _ * 2 | f` is `($ >> (_ * 2)) | f`.
- Any handler can come before `|`: an expression, a value, a lambda,
  `ptn::to<T>`, or another `| f`. Any callable can come after it: a
  function, a lambda, a pointer to member (`| &Point::y`) or `ptn::to<T>`.
  A pattern or a non-callable value after `|` is a compile error.
- `f` receives one value, the handler's result, and is checked
  against it at compile time even when the case is never selected. A
  `void` handler has no result to pass on.
- After a bare placeholder, such as `_` or a member name, `f`
  receives the bound value itself rather than a copy: a `const`
  reference for a borrowed subject, an rvalue for an owned one. So
  `$(ptn::is<T>) >> _ | f` costs the same as `$(ptn::is<T>) >> f`.
- `f`'s result is the case's result. An rvalue reference result is
  returned by value, since it would refer into a temporary.
- `case | f` keeps the dispatch plan and the generated code of the
  equivalent lambda, and a pack whose handlers and callables are all
  stateless is still cached as `const` by `ptn::static_on`.

There is no form for several values (`f(x, y * 2)`): write a lambda.

---

## Wildcard {#wildcard}

### `_` {#_-wildcard}

`_` is the public wildcard and fallback pattern.

```cpp
ptn::match(x) | on(
  ptn::eq<1> >> "one",
  _ >> "other"
);
```

The wildcard does not bind values by itself.

### `_[cond]` {#wildcard-guard}

`_[cond]` matches a value that satisfies `cond` and binds nothing. It is to
`_` what `$[cond]` is to `$`. `cond` is any guard: an expression over `_` or
a callable.

```cpp
ptn::match(n) | on(
  _[is_prime]   >> "prime",
  _[_ % 2 == 0] >> "even",
  _             >> "other"
);

int half = ptn::match(n) | on(_[_ % 2 == 0] >> [](int v) { return v / 2; },  // receives the value
                              _ >> 0);
```

Because it binds nothing, it tests a member or element without changing
what the handler receives:

```cpp
pt(_[is_prime], 0)    >> [](const Point &p) { /* the whole Point */ },
ptn::tup(_[_ > 0], $) >> [](int second) { /* only the second element */ },
```

- It works wherever a pattern does: top level, `ptn::any` / `ptn::all` / `ptn::neg`,
  `ptn::is<T>(...)`, `ptn::some(...)`, member and element positions.
- It is never a fallback, and never counts as coverage, like every guard.
- On an owned subject the guard only reads the value, so the selected
  handler can still take it.

---

## Literal Patterns {#literal-patterns}

### `ptn::eq<value>` and `ptn::eq<>(value)` {#eq}

Matches a value equal to the given one. As for `ptn::is<T>(p)`, the
angle brackets hold what is known at compile time and the parentheses
hold a subpattern. A plain value in a subpattern means equality, as in
`ptn::is<int>(0)` or `ptn::tup(0, _)`, so:

- `ptn::eq<V>`: equal to the constant V, such as a number, an
  enumerator or `true`. V is part of the type, so the match can be
  complete on `bool` without `_`, and the engine can consider static
  dispatch.
- `ptn::eq<>(x)`: no constant; the value matches the subpattern `x`. For
  a plain value, that is equality with `x`, compared at run time, for
  values known only then and, in C++17, for strings.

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

In C++20, V may also be a string literal or a constant of a structural
class type:

```cpp
ptn::match(command_name) | on(            // std::string, std::string_view or const char *
  ptn::eq<"quit"> >> quit,
  ptn::eq<"help"> >> help,
  _ >> unknown
);

ptn::match(color) | on(
  ptn::eq<Rgb{255, 0, 0}> >> "red",       // Rgb has a defaulted ==
  _ >> "other"
);
```

- A string constant is stored without its terminator and compared as a
  `std::basic_string_view` of its character type, so `ptn::eq<L"hi">`
  matches a `std::wstring` and `ptn::eq<u8"...">` a `std::u8string`.
  Strings have no complete domain, so a match on them still needs `_`.
- A number, enumerator or `bool` is the same pattern as in C++17.
- C++17 and C++20 translation units declare `eq` in different inline
  namespaces, so one program may contain both.

Each position may be empty, and the rule stays the same:

| Form | Matches |
|---|---|
| `ptn::eq<V>`, `ptn::eq<V>()` | a value equal to V; empty parentheses add no subpattern |
| `ptn::eq<>(x)` | a value equal to `x`, compared at run time |
| `ptn::eq<>(p)`, `p` a pattern | what `p` matches; `ptn::eq<>(p)` is `p` |
| `ptn::eq<V>(p)` | a value equal to V that also matches `p`, which gives the bindings: `ptn::eq<7>($) >> [](int v) { ... }` |
| `ptn::eq<>()` | nothing to match: a compile error that shows the forms above |

`ptn::eq<V>(p)` counts as coverage of V only when `p` matches every
value, as `_` and `$` do. For an owned subject, `p` sees the value only
after the constant matched, so a failed case moves nothing.

`ptn::eq<>` without parentheses is not a pattern either, and using it
as one is a compile error. Every form works with the operators and
combinators (`!ptn::eq<0>`, `ptn::eq<1> || ptn::eq<2>`) and as a
subpattern (`ptn::is<int>(ptn::eq<0>)`).


### `ptn::range<L, H>` {#range}

Matches an integer in the half-open interval `[L, H)`. `L` and `H` are
integers of one type with `L < H`, and the subject, of any integer
type, is compared by value.

```cpp
ptn::match(port) | on(
  ptn::range<0, 1024>     >> "system",
  ptn::range<1024, 49152> >> "registered",
  _                       >> "dynamic"
);
```

Inside [`on<ptn::within<L, H>>`](#on-within), ranges count as coverage;
on a plain integer subject, the list still needs `_`. For a bound known
only at run time, write a guard such as `$[_ >= lo && _ < hi]`.

### `ptn::lit(value)` and `ptn::val<value>` (removed) {#lit-val}

Replaced by [`ptn::eq`](#eq) and removed before v1.0 (#167):

| Before | After |
|---|---|
| `ptn::val<1>` | `ptn::eq<1>` |
| `ptn::lit(x)` | `ptn::eq<>(x)` |
| `ptn::lit("quit")` | `ptn::eq<>("quit")` |

Each pair is the same pattern, so the change does not affect what a
match does or how it compiles.

### `ptn::lit_ci(value)` (deprecated) {#lit_civalue-deprecated}

Deprecated, removed in v1.0. Using it warns at compile time.

Runtime ASCII case-insensitive string match. It folds only `A`-`Z`, which
is rarely the comparison a program needs for text, so the comparison is left
to the caller. Use a guard with your own comparison instead:

```cpp
// Before
ptn::match(s) | on(
  ptn::lit_ci("hello") >> 1,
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

ptn::match(s) | on(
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
ptn::match(x) | on(
  ptn::eq<0> >> -1,
  $ >> [](int v) { return v; }
);
```

An unguarded `$` (or its equivalent `$()`) can end the case list:
it matches every value and binds the whole subject. Borrowed subjects
bind by const reference; owned subjects follow the
[ownership rules](#owning-a-subject).
An existing trailing `_` remains valid. Guarded bindings such as
`$[_ > 0]` and bindings with subpatterns such as `$(ptn::is<int>)` still
need a fallback.

```cpp
ptn::match(v) | on(
  $(ptn::is<std::string>) >> [](const std::string &s) {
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
ptn::match(x) | on(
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

Decomposing a `ptn::has<...>` pattern, as in `auto [x, y] = pt;`, is deprecated
and will be removed in v1.0. The declaration warns even if the
names are unused. Use [member subpatterns](#has-subpatterns) to test or
bind each field where it is listed.

### `PTN_BIND(Type, names...)` (deprecated)

Member placeholders declared by `PTN_BIND` are deprecated and will be
removed in v1.0. Referencing a declared name triggers the warning.
Both ways of declaring placeholders use the same migration:

```cpp
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

// Before: choose either declaration for the old cases.
PTN_BIND(Point, x, y);
// or: auto [x, y] = pt;

ptn::match(p) | on(
  pt[x == 0 && y == 0] >> 0,
  $(pt)[x == y]        >> (x + y),
  _                    >> -1
);

// After
ptn::match(p) | on(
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

### `ptn::rng(lo, hi, mode)` (deprecated) {#rnglo-hi-mode-deprecated}

Deprecated, removed in v1.0, together with its mode tags
`pat::mod::closed`, `open`, `open_closed` and `closed_open`. Using any of them
warns at compile time.

`ptn::rng` was a range helper for single-bound-value guards. For constant
bounds, write [`ptn::range<L, H>`](#range), which is half-open and counts
as coverage in `on<ptn::within<L, H>>`. Otherwise write the comparison
as a guard expression:

| Before | After |
|---|---|
| `$[ptn::rng(0, 10)]` | `$[_ >= 0 && _ <= 10]` |
| `$[ptn::rng(0, 10, pat::mod::open)]` | `$[_ > 0 && _ < 10]` |
| `$[ptn::rng(0, 10, pat::mod::open_closed)]` | `$[_ > 0 && _ <= 10]` |
| `$[ptn::rng(0, 10, pat::mod::closed_open)]` | `$[_ >= 0 && _ < 10]` |
| `$ >> ptn::rng(0, 10)` | `$ >> (_ >= 0 && _ <= 10)` |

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
constexpr auto pt = ptn::has<&Point::x, &Point::y>;
pt($, $)[([](int x, int y) { return x < y; })]
```

---

## Structural Matching {#structural-matching}

### `ptn::has<&T::member...>` {#hastmember}

`ptn::has<>` describes structure.
Wrap it with `$(...)` to extract values.

```cpp
struct Point {
  int x;
  int y;
};

ptn::match(p) | on(
  $(ptn::has<&Point::x, &Point::y>) >> [](int x, int y) {
    return x + y;
  },
  _ >> 0
);
```

Properties:

- Member order is explicit and stable.
- Unlisted members are ignored.
- Validation happens at compile time.

### `ptn::has<&T::member...>(p...)` (experimental) {#has-subpatterns}

Calling a `ptn::has<...>` pattern with one subpattern per listed member matches
each member against its subpattern, in the order listed. A plain value is
treated as `ptn::eq<>(value)`, and `_` accepts any value:

```cpp
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

ptn::match(p) | on(
  pt(0, 0)          >> "origin",
  pt(_, 0)          >> "on x axis",
  ptn::has<&Point::y>(0) >> "on x axis",   // same as the case above
  _                 >> "elsewhere"
);
```

`$` (or `ptn::bnd`) at a subpattern position binds the member there. Handlers
receive the bindings left to right, in the order they are written. A
condition on one member attaches at its slot as `$[...]`; a guard that
combines several bindings is a lambda:

```cpp
ptn::match(p) | on(
  pt($[_ > 0], 0)                                 >> "positive x axis",
  pt($, $)[([](int x, int y) { return x == y; })] >> "diagonal",
  _                                               >> "elsewhere"
);

int doubled_x = ptn::match(p) | on(pt($, 0) >> [](int x) { return x * 2; }, _ >> 0);
```

A lambda guard needs the extra parentheses: C++ reads `[[` as the start of
an attribute.

Subpatterns nest to any depth and may be any pattern, including `ptn::is<T>`,
`ptn::any`, `ptn::neg` and `ptn::pred`:

```cpp
constexpr auto order = ptn::has<&Order::sku, &Order::qty, &Order::unit>;

ptn::match(e) | on(
  ptn::is<Order>(order(_, 0, _))          >> 0,
  ptn::is<Order>(order(_, $[_ > 100], $)) >> [](int q, int u) { return q * u * 9 / 10; },
  ptn::is<Order>(order(_, $, $))          >> [](int q, int u) { return q * u; },
  _                                       >> 0
);

ptn::match(line) | on(
  ptn::has<&Line::a, &Line::b>(pt($, _), pt(_, $)) >> [](int ax, int by) { return ax + by; },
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
- For an owned subject (`ptn::match(std::move(x))`), `$` passes each member as an
  rvalue, so a handler can take a move-only member by value. A subpattern or
  guard that fails consumes nothing, and later cases see the subject intact.
- This form is experimental: its syntax may still change before v1.0
  freezes it.

---

## Variant Matching {#variant-matching}

### `ptn::is<T>` {#ist}

Type-based `std::variant` match.

```cpp
ptn::match(v) | on(
  ptn::is<int> >> "int",
  ptn::is<std::string> >> [](const std::string &s) {
    return "str:" + s;
  },
  _ >> [] { return std::string("other"); }
);
```

### `ptn::alt<I>` {#alti}

Index-based `std::variant` match.

```cpp
ptn::match(v) | on(
  ptn::alt<0> >> "first",
  ptn::alt<1> >> [](const std::string &s) {
    return "second:" + s;
  },
  _ >> "other"
);
```

Rules:

- `ptn::is<T>` requires `T` to appear exactly once.
- `ptn::alt<I>` requires `I` to be in range.
- A handler taking one argument on `ptn::is<T>` or `ptn::alt<I>` receives the
  matched alternative directly without `$(...)`. Use `$(ptn::is<T>)` or
  `$(ptn::alt<I>)` when attaching a guard (`$(ptn::is<int>)[_ > 0]`), or put `$`
  on a nested `ptn::has<...>` to bind its members (`ptn::is<T>($(ptn::has<...>))`).
  See [member subpatterns](#has-subpatterns).
- `ptn::is<T>(p)` and `ptn::alt<I>(p)` also match the alternative against `p`. A plain
  value is treated as `ptn::eq<>(value)`: `ptn::is<int>(0)`, `ptn::alt<1>("hi")`.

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
  [`ptn::has<...>(p...)`](#has-subpatterns) for the members of a struct.
- Subpatterns nest: `ptn::tup(ptn::is<int>(ptn::bnd), ptn::some(ptn::bnd))`.
- A case whose subpatterns bind nothing passes its handler the subject.
- For an owned subject (`ptn::match(std::move(t))`), `ptn::bnd` passes each
  element as an rvalue, so a handler can take a move-only element by value.
  A subpattern or guard that fails consumes nothing.
- `ptn::tup` matches every value, and so completes a match as its last case,
  when each of its subpatterns does, such as `ptn::tup(ptn::_, ptn::bnd)`.
  Coverage across several cases, such as `ptn::tup(0, _)` with `ptn::tup(_, 0)`, is
  not analysed yet.

This form is experimental until v1.0. To match several subjects at once,
see [`ptn::match(a, b, ...)`](#match-multiple).

---

## Predicate Pattern {#predicate-pattern}

### `ptn::pred(f)` (deprecated) {#pred}

Deprecated, removed in v1.0. Using it warns at compile time.
[`_[f]`](#wildcard-guard) matches the same values and also binds nothing:

| Before | After |
|---|---|
| `ptn::pred(is_even)` | `_[is_even]` |
| `ptn::pred([](int v) { return v > 0; })` | `_[_ > 0]` or `_[([](int v) { return v > 0; })]` |
| `pt(ptn::pred(is_prime), 0)` | `pt(_[is_prime], 0)` |
| `ptn::any(ptn::pred(f), 0)`, `!ptn::pred(f)` | `ptn::any(_[f], 0)`, `!_[f]` |
| `$(ptn::pred(f))` | `$[f]` |

A lambda inside `_[...]` needs its own parentheses, since C++ reads `[[` as
the start of an attribute.

Matches when `f(subject)` returns a value that converts to `true`.

```cpp
constexpr auto even = ptn::pred([](int v) { return v % 2 == 0; });

ptn::match(x) | on(
  even >> "even",
  _ >> "odd"
);
```

Properties:

- Non-binding. A handler that takes no arguments is called with none; a
  handler that takes the value receives it, as for any non-binding pattern:
  `even >> [](int v) { return v / 2; }`. Use `$(ptn::pred(f))` to bind the value
  explicitly.
- `f` is called during matching, with the value at the pattern's position:
  the subject, or the alternative or member when `ptn::pred` is nested, as in
  `ptn::is<Circle>(ptn::pred([](const Circle &c) { return c.r > 0; }))`.
- `f` receives the value as a `const` lvalue, so it takes it by `const`
  reference or by copy. This also holds for an owned subject
  (`ptn::match(std::move(x))`): `ptn::pred` never moves from it, and a failed match
  leaves it available for later cases.
- `ptn::pred(f)` matches the same values as [`_[f]`](#wildcard-guard), which also
  binds nothing. Guards work inside `ptn::any`, `ptn::all` and `ptn::neg` and at nested
  positions too: `ptn::any($[_ > 0], 0)`, `!_[is_prime]`.

---

## Pattern Combinators {#pattern-combinators}

### `ptn::any(ps...)` {#anyps}

Matches when at least one sub-pattern matches (OR semantics). Short-circuits
on the first matching sub-pattern.

```cpp
ptn::match(x) | on(
  ptn::any(ptn::eq<1>, ptn::eq<2>, ptn::eq<3>) >> "1, 2, or 3",
  _ >> "other"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Sub-patterns are evaluated left-to-right; evaluation stops at the first
  match.
- Requires at least one sub-pattern. Each argument is a pattern or a plain
  value (arithmetic, enumeration or string), which is treated as
  `ptn::eq<>(value)`: `ptn::any('a', 'e', 'i')`.
- Operator sugar: `(a || b)` is equivalent to `ptn::any(a, b)`, and `b` may be a
  plain value: `(ptn::eq<>(' ') || '\n')`. Note that `>>` binds tighter than
  `||`, so parenthesize: `(ptn::eq<1> || 2) >> handler`.

### `ptn::all(ps...)` {#allps}

Matches only when every sub-pattern matches (AND semantics). Short-circuits
on the first mismatch.

```cpp
ptn::match(x) | on(
  ptn::all(ptn::any(ptn::eq<1>, ptn::eq<2>), ptn::eq<2>) >> "2",
  _ >> "other"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Sub-patterns are evaluated left-to-right; evaluation stops at the first
  mismatch.
- Requires at least one sub-pattern. Each argument is a pattern or a plain
  value, which is treated as `ptn::eq<>(value)`: `ptn::all(ptn::neg(0), ptn::neg(1))`.
- Operator sugar: `(a && b)` is equivalent to `ptn::all(a, b)`, and `b` may be a
  plain value. Note that `>>` binds tighter than `&&`, so parenthesize:
  `(p && q) >> handler`.

### `ptn::neg(p)` {#negp}

Negates the match result of a sub-pattern. `ptn::neg(p)` matches when `p` does
not match, and vice versa.

```cpp
ptn::match(x) | on(
  ptn::neg(ptn::eq<0>) >> "non-zero",
  _ >> "zero"
);
```

Properties:

- Non-binding: handlers receive zero arguments.
- Accepts exactly one sub-pattern (no zero- or multi-argument form). A plain
  value is treated as `ptn::eq<>(value)`: `ptn::neg(0)`.
- `ptn::neg(ptn::neg(p))` restores the original match behavior (double negation cancels).
- Operator sugar: `!p` is equivalent to `ptn::neg(p)` and needs no parentheses:
  `!ptn::eq<200> >> "error"`.

The pattern-level operators need a pattern on the left, and a pattern or a
plain value on the right, so they never collide with the guard-level `&&` /
`||` (which keep their `pred_and` / `pred_or` meaning inside `[...]`
guards).

A `bool` on the right is a plain value like any other: it is compared with
the subject, not tested as a condition. `(ptn::neg(0) && flag)` is
`ptn::all(ptn::neg(0), ptn::eq<>(flag))`, so it matches a subject equal to `flag`, not every
non-zero subject while `flag` is true. Use a guard to test a condition.

---

## Cached Case Packs {#cached-case-packs}

### `ptn::static_on(...)` {#static_on}

Cache a stateless `on(...)` factory.

```cpp
ptn::match(x) | ptn::static_on([] {
  return on(
    ptn::eq<1> >> 1,
    ptn::eq<2> >> 2,
    _ >> 0
  );
});
```

The cases are built on the first call and cached in a static. When
no handler keeps state (a captureless lambda, a constant such as
`>> 1`, or an expression such as `>> _ + 1`), the cache is `const`,
so the compiler can treat the cases as constants. `ptn::static_on` then
returns a `const` reference. A handler with state, such as a function
object with a counter, keeps a mutable cache, and its state persists
between calls.

### `PTN_ON(...)`

Convenience macro over `ptn::static_on(...)`, with the same caching rules.

```cpp
ptn::match(x) | PTN_ON(
  ptn::eq<1> >> 1,
  ptn::eq<2> >> 2,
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
constexpr auto classify = on(ptn::eq<1> >> 1, ptn::eq<2> >> 2, _ >> 0);

int a = ptn::match(x) | classify;
int b = ptn::match(compute()) | classify;
```

Handlers of a `const` case pack are called through a `const`
reference.

---

## Namespace Summary {#namespace-summary}

The public surface is available through `namespace ptn`, plus the macros listed
below:

- `ptn::match`
- `ptn::match<R>`
- `ptn::on`, `ptn::on<E>`, `ptn::on<ptn::within<L, H>>`
- `ptn::bad_domain`
- `ptn::to<T>`, `case | f`
- `ptn::eq<V>`, `ptn::eq<>(x)`, `ptn::range<L, H>`
- `ptn::lit_ci` (deprecated)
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
matching engine and metaprogramming helpers live under `ptn::detail`,
which is not part of the API and may change in any release. v1.0 has no
interface for writing patterns of your own; see the roadmap's
[Exploring](roadmap.md#exploring) section. The deprecated range mode
tags remain available under `ptn::pat::mod` until v1.0.

Configuration switch, defined by the user before including Patternia:

- `PTN_NO_DOLLAR`: leave out `$`; see [`ptn::bnd`](#bnd).

### `ptn::unqualified` {#unqualified}

Write `ptn::match` and every pattern with the `ptn::` prefix, and
import only the case syntax without it:

```cpp
using namespace ptn::unqualified;   // on, _, $, bnd

int sign(int n) {
  return ptn::match(n)
         | on(ptn::eq<0> >> 0,
              $[_ > 0] >> [](int v) { return v; },
              _ >> -1);
}
```

`ptn::unqualified` holds `on`, `_`, `$` and `bnd`, the
same entities as in `ptn`. Without `$` under `PTN_NO_DOLLAR`, it still
holds `bnd`. Operators such as `>>`, `||` and `!` need no import.

The prefix protects the other names. Under `using namespace ptn;`, a
local variable or parameter named `eq`, `is` or `tup` hides the
pattern, and the code fails to parse:

```cpp
using namespace ptn;
int run(int x, bool eq) {
  return match(x) | on(eq<1> >> 10, _ >> 0);   // error: expected primary-expression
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
  using namespace ptn::unqualified;

  int x = 2;
  int r = ptn::match(x) | on(
    ptn::eq<1> >> 10,
    ptn::eq<2> >> 20,
    _ >> 0
  );

  return r == 20 ? 0 : 1;
}
```
