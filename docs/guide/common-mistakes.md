# Common Mistakes

Typical mistakes when learning Patternia 1.0, what the compiler error means,
and how to fix each one.

---

## 1. Writing `0 >> 1` instead of `ptn::eq<0> >> 1`

In C++, `operator>>` cannot be overloaded when both operands are built-in
types, so `0 >> 1` is parsed as a bit shift (`0`), not a Patternia case.

```cpp
// Error: 0 >> 1 evaluates to int(0), which is not a case
ptn::match(x) | on(
  0 >> 1,
  _ >> 0
);
```

**Fix:** Wrap the literal in `ptn::eq<0>` (compile-time constant) or
`ptn::eq<>(v)` (runtime value):

```cpp
ptn::match(x) | on(
  ptn::eq<0> >> 1,
  _          >> 0
);
```

(Plain values *are* accepted inside patterns such as `ptn::any(0, 1)`,
`ptn::some(0)`, `ptn::tup(0, _)`, and `ptn::has<&Point::x>(0)`.)

---

## 2. Passing a runtime variable to `ptn::eq<V>` {#passing-runtime-value-to-val}

`ptn::eq<V>` takes a compile-time constant template argument.

```cpp
int target = get_target();
// Error: 'target' is not a constant expression
ptn::match(x) | on(ptn::eq<target> >> true, _ >> false);
```

**Fix:** Use `ptn::eq<>(target)` for runtime values:

```cpp
ptn::match(x) | on(ptn::eq<>(target) >> true, _ >> false);
```

---

## 3. Non-exhaustive match (missing case or missing `_`)

Every match must cover all possible values of its subject. For finite types
(`std::variant`, `bool`, one-byte `enum class`, `std::optional`/pointers,
checked `on<ptn::within<L, H>>`, and tuples/nested combinations of them),
Patternia checks exhaustiveness at compile time and names the missing case in
the diagnostic. For open types (`int`, `std::string`, wider enums), a total
fallback (`_` or `$`) is required.

```cpp
enum class Color : std::uint8_t { Red, Green, Blue };

// Error: missing case Color::Blue
int code(Color c) {
  return ptn::match(c) | on(
    ptn::eq<Color::Red>   >> 1,
    ptn::eq<Color::Green> >> 2
  );
}
```

Also note: runtime patterns (`ptn::eq<>(Color::Red)`) and guarded cases
(`ptn::is<Circle>[...]`) never count as compile-time coverage.

**Fix:** Handle every remaining case with static patterns (`ptn::eq<V>`,
`ptn::range<L, H>`, `ptn::is<T>`, `ptn::some`/`ptn::none`), or add a trailing
`_` fallback.

---

## 4. Redundant / unreachable case

On any checkable subject, a case that earlier cases already cover is a
compile-time error:

```cpp
// Error: second ptn::is<int> is unreachable
ptn::match(v) | on(
  ptn::is<int>         >> 1,
  ptn::is<int>         >> 2,
  ptn::is<std::string> >> 3
);
```

The same applies to enum aliases with identical underlying values. A trailing
`_` or `$` after a complete list stays allowed.

**Fix:** Remove the unreachable case, or place the more specific/guarded case
before the broader one.

---

## 5. `[[` parsed as a C++ attribute in lambda guards

Writing a lambda immediately inside `[...]` creates `[[`, which C++ parses as
the start of an attribute:

```cpp
// Error: syntax error because `[[` starts an attribute
pt($, $)[[](int x, int y) { return x == y; }] >> true
```

**Fix:** Wrap the lambda in parentheses:

```cpp
pt($, $)[([](int x, int y) { return x == y; })] >> true
```

---

## 6. Mismatched branch return types

When `ptn::match(x)` deduces its return type, all handlers must share a common
type (`std::common_type`). Distinct `std::variant` alternatives or mixed
`int` / `const char *` fail to deduce:

```cpp
// Error: no common type between Started and Stopped
ptn::match(action) | on(
  ptn::eq<Action::Start> >> Started{},
  ptn::eq<Action::Stop>  >> Stopped{}
);
```

**Fix:** Name the result type once with `ptn::match<R>(x)`:

```cpp
ptn::match<std::variant<Started, Stopped>>(action) | on(
  ptn::eq<Action::Start> >> Started{},
  ptn::eq<Action::Stop>  >> Stopped{}
);
```

---

## 7. Confusing `$` alone with narrowed handlers or `$(pattern)`

- A non-binding pattern (`ptn::is<int>`, `ptn::some`) already passes the
  narrowed value to a 1-argument handler — you do not need `$(...)` unless
  attaching a guard like `$(ptn::is<int>)[_ > 0]` or binding both the whole
  subject and subpatterns.
- `$` alone matches **every** value and binds the entire subject (e.g. the
  whole `std::variant`, not its `int` alternative).

```cpp
using Value = std::variant<int, std::string>;

// Wrong: `$` binds `Value`, not `int`
// $ >> [](int x) { ... }

// Right: `ptn::is<int>` narrows directly to `int`
ptn::match(v) | on(
  ptn::is<int>         >> [](int x) { return x; },
  ptn::is<std::string> >> [](const std::string &s) { return static_cast<int>(s.size()); }
);
```

---

## 8. Handler arity mismatch

The lambda's parameter count must match the bindings produced by the pattern
(left to right):

```cpp
constexpr auto pt = ptn::has<&Point::x, &Point::y>;

// Error: pt($, $) binds 2 ints, handler takes 1
// pt($, $) >> [](int x) { return x; }

// Right: use `_` for slots you do not need, or accept both bindings
pt($, _) >> [](int x) { return x; }
pt($, $) >> [](int x, int y) { return x + y; }
```

---

## 9. Capturing local variables inside `PTN_ON`

`PTN_ON(...)` caches the case pack in a function-local `static` variable, so
handlers and guards inside it cannot capture local variables.

**Fix:** Use plain `on(...)` whenever a guard or handler captures local state.

---

## 10. `$` rejected under `-pedantic-errors` or `-fno-dollars-in-identifiers`

`$` in identifiers is a common compiler extension, not standard C++.

**Fix:** Define `PTN_NO_DOLLAR` before `#include <ptn/patternia.hpp>` and use
`bnd` (`ptn::bnd`) instead of `$`.
