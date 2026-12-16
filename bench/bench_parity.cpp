// Parity benchmarks: each API shape in parity_kernels.hpp against
// the same code written by hand. scripts/bench_parity.py reports the
// time of each Patternia kernel as a ratio to its hand-written pair.

#include "parity_kernels.hpp"

#include <benchmark/benchmark.h>

#include <cstdio>
#include <cstdlib>

namespace {

  const parity::Workload &workload() {
    static const parity::Workload w = parity::make_workload(4096);
    return w;
  }

  template <parity::i64 (*Kernel)(const parity::Workload &)>
  void run(benchmark::State &state) {
    const parity::Workload &w = workload();
    for (auto _ : state) {
      benchmark::DoNotOptimize(Kernel(w));
    }
    state.SetItemsProcessed(state.iterations() * 4096);
  }

  // A pair that computes different results compares different work.
  const bool checked = [] {
    bool ok = true;
#define PTN_PARITY_CHECK(name, ptn_kernel, hand_kernel)             \
  if (ptn_kernel(workload()) != hand_kernel(workload())) {          \
    std::fprintf(stderr,                                            \
                 "parity: %s differs from %s\n",                    \
                 #ptn_kernel,                                       \
                 #hand_kernel);                                     \
    ok = false;                                                     \
  }
    PTN_PARITY_SCENARIOS(PTN_PARITY_CHECK)
#undef PTN_PARITY_CHECK
    if (!ok)
      std::exit(1);
    return ok;
  }();

#define PTN_PARITY_REGISTER(name, ptn_kernel, hand_kernel)          \
  BENCHMARK(run<ptn_kernel>)->Name("parity/" #name "/ptn");         \
  BENCHMARK(run<hand_kernel>)->Name("parity/" #name "/hand");
  PTN_PARITY_SCENARIOS(PTN_PARITY_REGISTER)
#undef PTN_PARITY_REGISTER

} // namespace
