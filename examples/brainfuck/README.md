# Brainfuck Compiler Example

A multi-pass Brainfuck compiler, static linter, C code generator, and
bytecode VM built with Patternia 1.0.

## Passes and Patternia Features Showcased

| Pass | Patternia features used |
|---|---|
| Lexer & parser (`bf_ptn.hpp`) | Dense `ptn::eq<V>` character/token dispatch, exhaustive one-byte `enum class` matching |
| `-O1` peephole & loop optimizer | `ptn::is<T>(ptn::has<...>(...))`, `ptn::match(a, b)` + `ptn::tup(...)` for adjacent IR fusion, inline guards `$[_ % 2 != 0]`, `ptn::any` / `||` |
| `-O2` partial evaluator | `ptn::some($)`, `ptn::some(0)`, `ptn::some(ptn::range<1, 256>)`, `ptn::none` over `std::optional<std::uint8_t>` tape cells (folds `tests/hello.bf` to a single `PrintStr` op) |
| Static linter | Multi-op structural and variant patterns detecting 5 warning categories (`DeadLeadingLoop`, `DeadAfterZero`, `InfiniteEmptyLoop`, `ConstantInfiniteLoop`, `SelfCancellingOps`) |
| IR dumper, C codegen & bytecode VM | Exhaustive `std::variant` dispatch without `_`, narrowed non-binding handlers, `ptn::match<R>`, `ptn::eq<V>` opcode dispatch |

## Build and Run

From the repository root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPTN_BUILD_EXAMPLES=ON -DPTN_BUILD_TESTS=OFF -DPTN_BUILD_BENCHMARKS=OFF
cmake --build build --target example_brainfuck
./build/example_brainfuck
```

CLI commands:

```bash
# Run all 9 bundled self-tests
./build/example_brainfuck test

# Execute a Brainfuck program (defaults to -O2)
./build/example_brainfuck run -f examples/brainfuck/tests/hello.bf

# Dump optimized IR (-O0, -O1, or -O2)
./build/example_brainfuck dump-ir -O2 -f examples/brainfuck/tests/hello.bf

# Emit standalone C code
./build/example_brainfuck emit -O2 -f examples/brainfuck/tests/hello.bf

# Run the static linter
./build/example_brainfuck lint -f examples/brainfuck/tests/lint.bf
```
