# Patterns Cookbook

Practical, copy-pasteable recipes for common C++ tasks in Patternia 1.0.
Every snippet uses `using namespace ptn::unqualified;` and compiles with
C++17 under `-Wall -Wextra -Werror`.

---

## 1. Finite State Machines & Checked Enum Domains

Use a one-byte `enum class` for automatic compile-time exhaustiveness, and
`on<E>` when decoding untrusted integers from the wire:

```cpp
#include <ptn/patternia.hpp>

#include <cstdint>

enum class ConnState : std::uint8_t { Idle, Connecting, Open, Closed };
enum class Event     : std::uint8_t { Connect, Ack, Close, Timeout };

ConnState step(ConnState state, Event ev) {
  using namespace ptn::unqualified;

  return ptn::match(state, ev) | on(
    ptn::tup(ptn::eq<ConnState::Idle>,       ptn::eq<Event::Connect>) >> ConnState::Connecting,
    ptn::tup(ptn::eq<ConnState::Connecting>, ptn::eq<Event::Ack>)     >> ConnState::Open,
    ptn::tup(ptn::eq<ConnState::Connecting>, ptn::eq<Event::Timeout>) >> ConnState::Closed,
    ptn::tup(_,                              ptn::eq<Event::Close>)   >> ConnState::Closed,
    _                                                                 >> state
  );
}

const char *decode_state(int raw_wire_byte) {
  using namespace ptn::unqualified;

  // Validates raw_wire_byte is a valid ConnState before dispatching;
  // throws ptn::bad_domain otherwise.
  return ptn::match(raw_wire_byte) | on<ConnState>(
    ptn::eq<ConnState::Idle>       >> "idle",
    ptn::eq<ConnState::Connecting> >> "connecting",
    ptn::eq<ConnState::Open>       >> "open",
    ptn::eq<ConnState::Closed>     >> "closed"
  );
}
```

---

## 2. AST / IR Passes Over `std::variant`

Compose `ptn::is<T>` with `ptn::has<...>(...)` to inspect nested IR nodes
cleanly while preserving exhaustiveness:

```cpp
#include <ptn/patternia.hpp>

#include <memory>
#include <variant>

struct Literal { int value; };
struct Add     { int delta; };
struct Mul     { int factor; };
struct Clear   {};

using Op = std::variant<Literal, Add, Mul, Clear>;

constexpr auto lit_op = ptn::has<&Literal::value>;
constexpr auto add_op = ptn::has<&Add::delta>;
constexpr auto mul_op = ptn::has<&Mul::factor>;

Op simplify(const Op &op) {
  using namespace ptn::unqualified;

  return ptn::match<Op>(op) | on(
    ptn::is<Add>(add_op(0))     >> [](const Add &a) { return a; },
    ptn::is<Mul>(mul_op(0))     >> Clear{},
    ptn::is<Mul>(mul_op(1))     >> Add{0},
    ptn::is<Literal>(lit_op($)) >> [](int v) { return Literal{v}; },
    ptn::is<Add>                >> [](const Add &a) { return a; },
    ptn::is<Mul>                >> [](const Mul &m) { return m; },
    ptn::is<Clear>              >> Clear{}
  );
}
```

For a full multi-pass compiler using this exact pattern (lexer, parser, `-O1`
peephole optimizer, `-O2` partial evaluator, static linter, C codegen, and
bytecode VM), see
[`examples/brainfuck/bf_ptn.hpp`](https://github.com/patternia/patternia/blob/main/examples/brainfuck/bf_ptn.hpp).

---

## 3. Peephole Fusion on Adjacent Pairs (`ptn::match(a, b)`)

Match two adjacent items together without nested `switch` / `std::get_if`
pyramids:

```cpp
#include <ptn/patternia.hpp>

#include <optional>
#include <variant>

struct Add  { int delta; };
struct Move { int offset; };
using Instr = std::variant<Add, Move>;

constexpr auto add_d = ptn::has<&Add::delta>;
constexpr auto mov_o = ptn::has<&Move::offset>;

std::optional<Instr> fuse(const Instr &a, const Instr &b) {
  using namespace ptn::unqualified;

  return ptn::match<std::optional<Instr>>(a, b) | on(
    ptn::tup(ptn::is<Add>(add_d($)),  ptn::is<Add>(add_d($)))
      >> [](int x, int y) -> std::optional<Instr> { return Add{x + y}; },
    ptn::tup(ptn::is<Move>(mov_o($)), ptn::is<Move>(mov_o($)))
      >> [](int x, int y) -> std::optional<Instr> { return Move{x + y}; },
    _ >> std::nullopt
  );
}
```

---

## 4. Optional & Pointer Pipelines (`ptn::some` / `ptn::none`)

Combine `ptn::some` with `ptn::range<L, H>`, guards, or nested `ptn::has` to
inspect nullable data in one expression:

```cpp
#include <ptn/patternia.hpp>

#include <cstdint>
#include <optional>

const char *classify_cell(const std::optional<std::uint8_t> &cell) {
  using namespace ptn::unqualified;

  return ptn::match(cell) | on(
    ptn::some(0)                  >> "known zero",
    ptn::some(ptn::range<1, 128>) >> "known low byte",
    ptn::some                     >> "known high byte",
    ptn::none                     >> "unknown"
  );
}
```

---

## 5. Checked Integer Intervals (`on<ptn::within<L, H>>`)

Partition a bounded integer range with static interval coverage checking:

```cpp
#include <ptn/patternia.hpp>

const char *http_bucket(int status) {
  using namespace ptn::unqualified;

  return ptn::match(status) | on<ptn::within<100, 600>>(
    ptn::range<100, 200> >> "informational",
    ptn::range<200, 300> >> "success",
    ptn::range<300, 400> >> "redirect",
    ptn::range<400, 500> >> "client error",
    ptn::range<500, 600> >> "server error"
  );
}
```

Leaving a gap (for example omitting `300..399`) or overlapping two ranges
fails at compile time. Passing `99` or `600` at run time throws
`ptn::bad_domain`.

---

## 6. Move-Only Ownership Handoff

Move an rvalue subject into `ptn::match(std::move(...))`. Failed guards and
non-matching cases only observe by `const &`; only the selected handler
consumes the value:

```cpp
#include <ptn/patternia.hpp>

#include <memory>
#include <utility>
#include <variant>

struct Job   { int priority; };
struct Stop  {};
using Msg = std::variant<std::unique_ptr<Job>, Stop>;

std::unique_ptr<Job> take_high_priority(Msg msg) {
  using namespace ptn::unqualified;

  return ptn::match<std::unique_ptr<Job>>(std::move(msg)) | on(
    $(ptn::is<std::unique_ptr<Job>>)[([](const std::unique_ptr<Job> &p) {
      return p && p->priority >= 10;
    })] >> [](std::unique_ptr<Job> p) { return p; },
    ptn::is<std::unique_ptr<Job>> >> [](std::unique_ptr<Job>) { return nullptr; },
    ptn::is<Stop>                 >> nullptr
  );
}
```

---

## 7. Strict `-pedantic-errors` Builds (`PTN_NO_DOLLAR` + `ptn::bnd`)

If your build forbids `$` in identifiers (`-pedantic-errors` or
`-fno-dollars-in-identifiers`), define `PTN_NO_DOLLAR` before including
Patternia and use `bnd` (`ptn::bnd`) everywhere you would write `$`:

```cpp
#define PTN_NO_DOLLAR
#include <ptn/patternia.hpp>

int double_positive(int x) {
  using namespace ptn::unqualified;

  return ptn::match(x) | on(
    bnd[_ > 0] >> (_ * 2),
    _          >> 0
  );
}
```
