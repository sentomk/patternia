# Patternia Benchmark Report

- Source: `bench_results/ptn_bench.json`
- Scenarios: `8`
- Patternia fastest: `3/8`
- Average Patternia gap vs fastest: `+14.35%`
- Largest Patternia gap: `CommandParser` `+37.04%` vs `StdVisit`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CommandParser | PatterniaPipe | 4/4 | 2.631 | StdVisit | 1.920 | +37.04% | 0.27 | slow |
| ProtocolRouter | PatterniaPipe | 4/4 | 2.001 | StdVisit | 1.474 | +35.73% | 0.48 | slow |
| PacketMixedHeavyBind | PatterniaPipe | 2/2 | 1.872 | Switch | 1.439 | +30.06% | 0.32 | slow |
| VariantAltHotGuarded | PatterniaPipe | 3/4 | 0.780 | Sequential | 0.701 | +11.24% | 0.28 | watch |
| VariantAltHot | PatterniaPipe | 2/4 | 0.624 | SwitchIndex | 0.620 | +0.73% | 0.31 | close |
| PacketMixed | PatterniaPipe | 1/2 | 1.451 | PatterniaPipe | 1.451 | +0.00% | 4.96 | fastest |
| VariantMixed | PatterniaPipe | 1/4 | 0.980 | PatterniaPipe | 0.980 | +0.00% | 0.46 | fastest |
| VariantMixedGuarded | PatterniaPipe | 1/4 | 1.421 | PatterniaPipe | 1.421 | +0.00% | 1.06 | fastest |

---

## Per-Scenario Details
### CommandParser

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.920 | fastest | -27.03% | 0.27 |
| IfElse | 2.208 | +14.98% | -16.09% | 0.74 |
| Switch | 2.501 | +30.24% | -4.96% | 0.60 |
| **PatterniaPipe** | 2.631 | +37.04% | - | 0.27 |

### ProtocolRouter

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.474 | fastest | -26.32% | 0.57 |
| Switch | 1.631 | +10.66% | -18.47% | 0.39 |
| IfElse | 1.774 | +20.33% | -11.35% | 0.39 |
| **PatterniaPipe** | 2.001 | +35.73% | - | 0.48 |

### PacketMixedHeavyBind

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.439 | fastest | -23.11% | 0.52 |
| **PatterniaPipe** | 1.872 | +30.06% | - | 0.32 |

### VariantAltHotGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Sequential | 0.701 | fastest | -10.10% | 0.22 |
| SwitchIndex | 0.779 | +11.22% | -0.02% | 0.30 |
| **PatterniaPipe** | 0.780 | +11.24% | - | 0.28 |
| StdVisit | 0.991 | +41.40% | +27.11% | 0.23 |

### VariantAltHot

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.620 | fastest | -0.72% | 2.53 |
| **PatterniaPipe** | 0.624 | +0.73% | - | 0.31 |
| Sequential | 0.625 | +0.76% | +0.04% | 0.56 |
| StdVisit | 0.631 | +1.76% | +1.02% | 0.33 |

### PacketMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 1.451 | fastest | - | 4.96 |
| Switch | 1.457 | +0.41% | +0.41% | 1.23 |

### VariantMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.980 | fastest | - | 0.46 |
| SwitchIndex | 1.019 | +4.02% | +4.02% | 2.75 |
| StdVisit | 1.102 | +12.43% | +12.43% | 0.30 |
| Sequential | 1.231 | +25.58% | +25.58% | 0.47 |

### VariantMixedGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 1.421 | fastest | - | 1.06 |
| StdVisit | 1.495 | +5.18% | +5.18% | 0.54 |
| SwitchIndex | 1.516 | +6.67% | +6.67% | 1.87 |
| Sequential | 1.529 | +7.58% | +7.58% | 1.88 |

