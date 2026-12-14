# From Control Flow to Pattern Matching

Patternia is useful when branching logic wants to be read as a list of cases
instead of a sequence of checks.

## Value Dispatch

A simple `switch`-style decision maps directly to ordered cases:

```cpp
auto describe(int x) {
  using namespace ptn::unqualified;

  return ptn::match(x) | on(
    ptn::eq<0> >> "zero",
    ptn::eq<1> >> "one",
    _ >> "many"
  );
}
```

## Constraint-Based Dispatch

Once ordering and overlapping conditions matter, bind the subject explicitly and
attach guards:

```cpp
auto bucket(int x) {
  using namespace ptn::unqualified;

  return ptn::match(x) | on(
    $[_ < 0] >> 0,
    $[_ < 10] >> 1,
    $[_ < 100] >> 2,
    _ >> 3
  );
}
```

## Structured Data

Patternia keeps structure, constraints, and behavior in one visible case list:

```cpp
struct User {
  int age;
  bool active;
};

auto label(const User &u) {
  using namespace ptn::unqualified;

  return ptn::match(u) | on(
    $(ptn::has<&User::active>)[_ == false] >> "inactive",
    $(ptn::has<&User::age>)[_ < 18] >> "minor",
    _ >> "adult"
  );
}
```

## Takeaway

The shift is simple:

- use literal cases for value dispatch
- use explicit binding and guards for constrained cases
- keep the fallback visible as `_`
