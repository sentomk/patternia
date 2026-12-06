# Patternia Benchmark Report

- Source: `bench_results/ptn_bench.json`
- Scenarios: `8`
- Patternia fastest: `0/8`
- Average Patternia gap vs fastest: `+12.98%`
- Largest Patternia gap: `ProtocolRouter` `+24.84%` vs `StdVisit`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ProtocolRouter | PatterniaPipe | 2/4 | 1.460 | StdVisit | 1.169 | +24.84% | 2.02 | slow |
| VariantMixedGuarded | PatterniaPipe | 4/4 | 1.113 | SwitchIndex | 0.917 | +21.39% | 0.85 | slow |
| CommandParser | PatterniaPipe | 2/4 | 1.331 | StdVisit | 1.116 | +19.32% | 0.43 | watch |
| VariantAltHotGuarded | PatterniaPipe | 3/4 | 0.683 | Sequential | 0.588 | +16.26% | 0.93 | watch |
| VariantAltHot | PatterniaPipe | 3/4 | 0.521 | SwitchIndex | 0.474 | +9.87% | 0.26 | watch |
| PacketMixed | PatterniaPipe | 2/2 | 1.339 | Switch | 1.236 | +8.31% | 1.13 | watch |
| PacketMixedHeavyBind | PatterniaPipe | 2/2 | 1.490 | Switch | 1.460 | +2.10% | 0.22 | close |
| VariantMixed | PatterniaPipe | 3/4 | 0.793 | StdVisit | 0.779 | +1.79% | 0.36 | close |

---

## Per-Scenario Details
### ProtocolRouter

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.169 | fastest | -19.89% | 0.42 |
| **PatterniaPipe** | 1.460 | +24.84% | - | 2.02 |
| IfElse | 1.670 | +42.78% | +14.37% | 0.43 |
| Switch | 1.778 | +52.05% | +21.80% | 0.20 |

### VariantMixedGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.917 | fastest | -17.62% | 1.74 |
| Sequential | 0.998 | +8.81% | -10.36% | 0.36 |
| StdVisit | 0.998 | +8.89% | -10.30% | 0.27 |
| **PatterniaPipe** | 1.113 | +21.39% | - | 0.85 |

### CommandParser

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.116 | fastest | -16.19% | 1.67 |
| **PatterniaPipe** | 1.331 | +19.32% | - | 0.43 |
| Switch | 1.381 | +23.80% | +3.75% | 0.14 |
| IfElse | 1.591 | +42.57% | +19.48% | 1.57 |

### VariantAltHotGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Sequential | 0.588 | fastest | -13.98% | 0.17 |
| SwitchIndex | 0.588 | +0.05% | -13.94% | 0.16 |
| **PatterniaPipe** | 0.683 | +16.26% | - | 0.93 |
| StdVisit | 0.750 | +27.56% | +9.72% | 0.77 |

### VariantAltHot

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.474 | fastest | -8.98% | 0.38 |
| StdVisit | 0.520 | +9.76% | -0.10% | 0.25 |
| **PatterniaPipe** | 0.521 | +9.87% | - | 0.26 |
| Sequential | 0.627 | +32.21% | +20.34% | 1.45 |

### PacketMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.236 | fastest | -7.67% | 0.16 |
| **PatterniaPipe** | 1.339 | +8.31% | - | 1.13 |

### PacketMixedHeavyBind

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.460 | fastest | -2.06% | 1.95 |
| **PatterniaPipe** | 1.490 | +2.10% | - | 0.22 |

### VariantMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 0.779 | fastest | -1.76% | 0.22 |
| SwitchIndex | 0.782 | +0.38% | -1.39% | 0.49 |
| **PatterniaPipe** | 0.793 | +1.79% | - | 0.36 |
| Sequential | 0.900 | +15.51% | +13.47% | 0.34 |

