## Common Mistakes

This guide covers typical errors when using Patternia and explains what the compiler diagnostics mean.

## Passing a run-time value to `ptn::eq<V>` {#passing-runtime-value-to-val}

The `ptn::eq<V>` pattern is for compile-time constants. It allows the compiler to generate optimized jump tables or direct comparisons.

```cpp
int main(int argc, char** argv) {
  int target = std::atoi(argv[1]);
  int x = 42;

  // Error: target is not a constant expression
  auto result = ptn::match(x) | on(
    ptn::eq<target> >> true,
    _ >> false
  );
}
```

> What the compiler says:
> "non-type template argument is not a constant expression" or "the value of 'target' is not usable in a constant expression".

**Fix:** Pass a run-time value in parentheses: `ptn::eq<>(v)`.

```cpp
auto result = ptn::match(x) | on(
  ptn::eq<>(target) >> true,
  _ >> false
);
```

## Missing wildcard fallback

Patternia requires exhaustive matching. If you don't provide a catch-all case, the matcher won't compile because it cannot guarantee a return value for all possible inputs.

```cpp
int describe(int x) {
  return ptn::match(x) | on(
    ptn::eq<0> >> 0,
    ptn::eq<1> >> 1
    // Error: no fallback provided
  );
}
```

> What the compiler says:
> "static_assert failed: match must be exhaustive" or a long error involving `unresolved_match` types.

**Fix:** Add a wildcard `_` fallback.

```cpp
return ptn::match(x) | on(
  ptn::eq<0> >> 0,
  ptn::eq<1> >> 1,
  _ >> -1
);
```

## Lambda captures in PTN_ON

The `PTN_ON` macro caches the entire matcher in a function-local static variable. This means any handlers inside it must be stateless.

```cpp
int search(int x, int limit) {
  return ptn::match(x) | PTN_ON(
    $[_ < limit] >> [] { return true; }, // Error: 'limit' cannot be captured
    _ >> [] { return false; }
  );
}
```

> What the compiler says:
> "a static variable cannot have a non-static data member as a capture" or "lambda in a static context cannot capture variables".

**Fix:** Use the raw `on(...)` pipeline if you need captures, or pass state through a handler struct.

```cpp
return ptn::match(x) | on(
  $[_ < limit] >> [] { return true; },
  _ >> [] { return false; }
);
```

## Misusing the binding wildcard `$` alone vs `$(pattern)`

The `$` wildcard binds the entire subject to a handler argument. If you want to bind a specific sub-pattern or type, you must wrap it in `$(...)`.

```cpp
using Value = std::variant<int, std::string>;

void process(Value v) {
  ptn::match(v) | on(
    // Wrong: $ alone matches everything and binds it as Value
    $ >> [](int x) { /* ... */ }, 
    
    // Correct: $(ptn::is<int>) binds only when it's an int
    $(ptn::is<int>) >> [](int x) { /* ... */ },
    _ >> []{}
  );
}
```

> What the compiler says:
> "no matching function for call to object of type '(lambda)'" because the handler expects `int` but `$` provides the original subject type.

**Fix:** Use `$(pattern)` to bind specific patterns. Use `$` only when you want to bind the whole subject regardless of its internal structure.

## Handler arity mismatch

The number of arguments in your lambda handler must exactly match the number of bindings produced by the pattern.

```cpp
struct Point { int x; int y; };

void move(Point p) {
  ptn::match(p) | on(
    $(ptn::has<&Point::x, &Point::y>) >> [](int x) { // Error: pattern binds 2 values, handler takes 1
      std::cout << x << "\n";
    },
    _ >> []{}
  );
}
```

> What the compiler says:
> "static_assert failed: handler arity does not match pattern bindings" or "too few arguments to function call".

**Fix:** Match the handler parameters to the pattern bindings.

```cpp
$(ptn::has<&Point::x, &Point::y>) >> [](int x, int y) {
  std::cout << x << ", " << y << "\n";
}
```

## Return type inconsistency

When using `ptn::match` as an expression, every case must return the same type (or types that share a common result type like a base class or `std::common_type`).

```cpp
auto result = ptn::match(x) | on(
  ptn::eq<1> >> 100,      // Returns int
  ptn::eq<2> >> "error",  // Returns const char*
  _ >> 0
);
```

> What the compiler says:
> "static_assert failed: all handlers must return the same type" or "no matching member function for call to 'apply'".

**Fix:** Ensure all branches return compatible types. Use explicit casts or `std::string` constructors if the types must differ.

```cpp
auto result = ptn::match(x) | on(
  ptn::eq<1> >> std::string("100"),
  ptn::eq<2> >> std::string("error"),
  _ >> std::string("0")
);
```

Or name the result type once with `ptn::match<R>(x)`. Each handler's result
then only has to convert to `R`:

```cpp
std::string result = ptn::match<std::string>(x) | on(
  ptn::eq<1> >> "100",
  ptn::eq<2> >> "error",
  _ >> "0"
);
```

This is also how to return a `std::variant` whose alternatives have
no common type.
