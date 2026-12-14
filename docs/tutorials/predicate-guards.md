# Custom Predicate Guards

Guards refine an already-bound case.
In Patternia, they live inside the case definition:

```cpp
ptn::match(x) | on(
  $[_ > 0 && _ < 10] >> "small",
  _ >> "other"
);
```

## Single-Value Guards

Use `_` for a case that binds exactly one value.

```cpp
ptn::match(x) | on(
  $[_ == 0 || _ == 1] >> "edge",
  _ >> "other"
);
```

For a single bound value, `_` is the guard placeholder:

```cpp
ptn::match(x) | on(
  $[_ == 0 || _ == 1] >> "edge",
  _ >> "other"
);
```

Write a range as two comparisons joined with `&&`:

```cpp
ptn::match(x) | on(
  $[_ >= 0 && _ <= 10] >> "closed",
  $[_ > 0 && _ < 10] >> "open",
  _ >> "other"
);
```

## Multi-Value Guards

Bind the fields used in the comparison. The guard receives their values in
the order listed:

```cpp
struct Point {
  int x;
  int y;
};

constexpr auto pt = ptn::has<&Point::x, &Point::y>;

ptn::match(p) | on(
  pt($, $)[([](int x, int y) { return x == y; })] >> "diagonal",
  _ >> "other"
);
```

## Use Lambdas for Domain Logic

When the rule is not a short relational expression, use a predicate.

```cpp
auto is_prime = [](int v) {
  if (v < 2) {
    return false;
  }
  for (int i = 2; i * i <= v; ++i) {
    if (v % i == 0) {
      return false;
    }
  }
  return true;
};

ptn::match(x) | on(
  $[is_prime] >> "prime",
  _ >> "composite"
);
```

You can mix a placeholder expression with a named predicate:

```cpp
auto valid_id = [](int v) {
  return v % 7 == 0;
};

ptn::match(x) | on(
  $[_ > 0 && valid_id] >> "valid",
  _ >> "invalid"
);
```

## Guideline

Use placeholder expressions for short, local constraints.
Use lambdas for logic that deserves a name.
