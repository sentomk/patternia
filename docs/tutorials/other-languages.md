# Pattern Matching in Other Languages

If you already know Rust, Scala, Haskell, or OCaml, Patternia should feel
familiar at the semantic level:

- matching is expression-oriented
- cases are ordered
- the first matching case wins
- fallback is explicit

## Expression-Oriented Matching

Rust:

```rust
let label = match x {
    0 => "zero",
    1 => "one",
    _ => "many",
};
```

Patternia:

```cpp
auto label = ptn::match(x) | on(
  ptn::eq<0> >> "zero",
  ptn::eq<1> >> "one",
  _ >> "many"
);
```

## Explicit Binding

Many languages bind inside the pattern syntax.
Patternia keeps binding explicit because it is a C++ library:

```cpp
ptn::match(value) | on(
  $ >> [](auto v) { process(v); },
  _ >> [] {}
);
```

## Guards

Patternia guards refine a bound case:

```cpp
auto label = ptn::match(x) | on(
  $[_ > 0 && _ < 10] >> "small",
  _ >> "other"
);
```

## Structural Matching

Without native language destructuring, Patternia uses explicit member pointers:

```cpp
constexpr auto u = ptn::has<&User::age, &User::active>;

auto label = ptn::match(user) | on(
  u($[_ < 18], true) >> "minor",
  _ >> "adult"
);
```

## Mental Model

Patternia does not try to copy another language's syntax.
It translates the same ideas into a small C++ DSL:

- explicit subject
- explicit bindings
- explicit fallback
