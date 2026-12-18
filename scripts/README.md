# Benchmark Scripts

## 1) Stage two result files into a standard location

```powershell
py -3 scripts/bench_stage_results.py \
  --baseline "F:/code-backup/patternia/build/bench/result.json" \
  --current "F:/code/patternia/build/bench/result.json"
```

This writes:

- `bench/results/baseline/result.json`
- `bench/results/current/result.json`

(If you pass a directory, the script auto-appends `result.json`.)

## 2) Generate chart + markdown report

```powershell
py -3 scripts/bench_compare.py
```

Default outputs:

- `build/bench/compare/bench_compare.png`
- `build/bench/compare/bench_compare.md`

## 2.1) Single-file visualization (multi-impl in one JSON)

Use this when one JSON already contains multiple implementations
(Patternia / if-else / switch / std::visit) and you want per-scenario
comparison.

```powershell
py -3 scripts/bench_single_report.py `
  --input build/variant_all.json `
  --include "Variant|ProtocolRouter|CommandParser" `
  --outdir build/bench/single `
  --prefix single_impl
```

Outputs:

- `build/bench/single/single_impl.png`
- `build/bench/single/single_impl.md`
- `build/bench/single/single_impl.csv`

The PNG is a Patternia-focused gap map:

- each scenario is normalized to its fastest implementation (`1.00x`)
- the Patternia result is the diamond marker
- grey dots are alternative implementations
- rows are sorted by the largest Patternia gap first

The CSV includes filter-ready columns:

- `is_patternia`
- `fastest_impl`
- `impl_vs_fastest_pct`
- `impl_vs_patternia_pct`
- `patternia_rank`
- `patternia_vs_fastest_pct`
- `patternia_status`

You can also rebuild a report from an existing CSV:

```powershell
py -3 scripts/bench_single_report.py `
  --input bench_results/charts/latest.csv `
  --outdir bench_results/charts `
  --prefix latest
```

## Optional args

```powershell
py -3 scripts/bench_compare.py \
  --include "PacketMixedHeavyBind" \
  --label-baseline "backup" \
  --label-current "current" \
  --prefix "packet_heavy"
```

## 3) Stable variant run profile (mixed + microbench)

Variant benchmarks now include an in-code stable profile (ns unit, min time,
repetitions, aggregate report). You can run the variant suite directly:

```powershell
.\build\bench\ptn_bench.exe `
  --benchmark_filter="Variant(Mixed|AltHot)" `
  --benchmark_out=build/bench/result.json `
  --benchmark_out_format=json
```

## 4) Regression gate (CI-friendly)

```powershell
py -3 scripts/bench_compare.py \
  --include "Variant(Mixed|AltHot)" \
  --fail-if-regress-pct 3.0 \
  --fail-if-mean-regress-pct 1.5
```

- `--fail-if-regress-pct`: fail when any selected benchmark regresses beyond threshold.
- `--fail-if-mean-regress-pct`: fail when mean regression across selected benchmarks exceeds threshold.

## CI change detection

`scripts/ci_changes.py` decides which CI work a pull request needs. Every
workflow starts with a `changes` job that runs it and exposes two outputs:

- `code`: false only when every changed file is documentation, agent
  instructions (`ai/`) or packaging metadata (`packaging/`);
  see `NON_CODE_PREFIXES` and `NON_CODE_FILES` in the script.
- `perf`: true when a changed file can affect benchmark results.

Jobs that branch protection requires keep running and skip only their
steps, so their check names are still reported (a skipped matrix job would
be reported under its unexpanded name and never satisfy the requirement).
Other jobs (clang-tidy, fuzz, the benchmark comparison) are skipped whole.
Pushes, scheduled runs and manual runs always report true, and so does any
case where the changed files cannot be listed. To check a path set locally:

```bash
python3 scripts/ci_changes.py docs/index.md README.md
```

## Dependency

```bash
python3 -m pip install -r tools/requirements-bench.txt
```

## Codegen gate

`check_codegen.py` compiles a probe from `tests/codegen/` to assembly
and fails when the probe's match is no longer fully inlined or no
longer uses keyed dispatch. Every probe is checked for calls to
out-of-line code, more than 64 bytes of reserved stack and more than 8
writes to the stack. A probe can also limit its conditional branches,
which catches a chain or tree of comparisons where a table is
expected. None of these depend on how the compiler lowers a `switch`.
The check is deterministic, so unlike the timing benchmarks it blocks
a pull request. CTest runs it as `codegen.<probe>` on GCC and Clang:

```bash
ctest --test-dir build -R codegen --output-on-failure
```

Run one probe by hand:

```bash
python3 scripts/check_codegen.py --compiler g++ --include include \
  --source tests/codegen/literal_dense_64.cpp
```

Add a probe by creating `tests/codegen/<name>.cpp` with one
`ptn_codegen_probe` function and listing `<name>` in
`PTN_CODEGEN_PROBES` in `tests/CMakeLists.txt`. Options follow the
name, separated by colons:

- `max-branches=N` for a match that should be keyed. A table has only
  its bounds check, so a small number is enough.
- `max-instructions=N` only when the code size does not grow with the
  number of cases: a dense match may become a jump table with a few
  instructions per case. Set it to a few times the current count.
- `reference=F` to compare with a hand-written function `F` in the
  same file, and `reference-slack=N` when some compilers in the CI
  matrix lower the match a little less tightly than the reference.
  Keep the slack well below the size of the code the probe guards
  against.

## Parity with hand-written code

The timing benchmarks above compare a branch with its base, so they
catch a regression, but not a match that was slower than the code it
replaces from the start. `bench/parity_kernels.hpp` holds one pair of
kernels per API shape: `ptn_<name>` with Patternia and `hand_<name>`
with the `switch`, `std::visit`-style `get_if` or `if` chain a user
would write instead. Each kernel loops over a workload, and its
handlers capture state and have side effects, as real handlers do, so
the code measured is what a compiler emits inside a hot loop.

Compare the code of each pair: instructions, calls (and calls into
Patternia's own helpers), stack stores and jump tables. The header is
compiled alone, so any compiler and level can be checked:

```bash
python3 scripts/bench_parity.py code \
  --compiler g++-12 --compiler clang++-19 --opt=-O2 --opt=-O3
# macOS (AArch64):
python3 scripts/bench_parity.py code --compiler clang++ \
  --objdump llvm-objdump --opt=-O2
```

Time each pair, as the ratio of the Patternia kernel to its
hand-written one:

```bash
cmake --build build --target ptn_bench_parity
python3 scripts/bench_parity.py time \
  --bench build/bench/ptn_bench_parity --repetitions 7
```

The workloads are random, so the time of a pair also depends on
whether the compiler lowered each side to branches, a jump table or a
conditional move: a ratio can swing either way between compilers. The
code comparison is the stable signal. `ptn_bench_parity` checks before
timing that each pair computes the same result.

Add a scenario by writing both kernels in `parity_kernels.hpp` and
listing them in `PTN_PARITY_SCENARIOS`.

## Coverage reporting

`scripts/coverage_report.py` turns LLVM source-based coverage output
(`llvm-cov export -format=lcov` and `llvm-cov export -format=text
-summary-only`) plus an optional pull-request diff into:

- `coverage-summary.json` (schema v1 totals and per-file uncovered patch
  lines, uploaded as the `coverage-report` artifact for Yanogawa and
  published as `summary.json` on the `coverage-data` orphan branch)
- `badge.json` (Shields.io endpoint badge JSON)
- `README.md` (summary written to `$GITHUB_STEP_SUMMARY` and
  `coverage-data/README.md`)

Run its unit tests with:

```bash
python3 -m unittest discover -s scripts -p 'test_*.py' -v
```
