# Patternia Benchmark Report

- Source: `bench_results/ptn_bench.json`
- Scenarios: `8`
- Patternia fastest: `0/8`
- Average Patternia gap vs fastest: `+12.85%`
- Largest Patternia gap: `VariantMixedGuarded` `+22.43%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| VariantMixedGuarded | PatterniaPipe | 4/4 | 1.122 | SwitchIndex | 0.916 | +22.43% | 1.12 | slow |
| ProtocolRouter | PatterniaPipe | 2/4 | 1.425 | StdVisit | 1.170 | +21.85% | 1.07 | slow |
| CommandParser | PatterniaPipe | 2/4 | 1.339 | StdVisit | 1.130 | +18.49% | 0.27 | watch |
| VariantAltHotGuarded | PatterniaPipe | 3/4 | 0.691 | SwitchIndex | 0.585 | +18.01% | 0.92 | watch |
| VariantAltHot | PatterniaPipe | 3/4 | 0.524 | SwitchIndex | 0.478 | +9.61% | 0.34 | watch |
| PacketMixed | PatterniaPipe | 2/2 | 1.339 | Switch | 1.238 | +8.13% | 0.23 | watch |
| PacketMixedHeavyBind | PatterniaPipe | 2/2 | 1.498 | Switch | 1.463 | +2.44% | 0.37 | close |
| VariantMixed | PatterniaPipe | 3/4 | 0.794 | StdVisit | 0.780 | +1.82% | 0.28 | close |

---

## Per-Scenario Details
### VariantMixedGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.916 | fastest | -18.32% | 1.09 |
| Sequential | 0.993 | +8.42% | -11.44% | 0.18 |
| StdVisit | 0.995 | +8.54% | -11.35% | 0.18 |
| **PatterniaPipe** | 1.122 | +22.43% | - | 1.12 |

### ProtocolRouter

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.170 | fastest | -17.93% | 0.56 |
| **PatterniaPipe** | 1.425 | +21.85% | - | 1.07 |
| IfElse | 1.667 | +42.51% | +16.96% | 0.54 |
| Switch | 1.779 | +52.08% | +24.81% | 0.59 |

### CommandParser

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.130 | fastest | -15.61% | 2.78 |
| **PatterniaPipe** | 1.339 | +18.49% | - | 0.27 |
| Switch | 1.378 | +21.90% | +2.87% | 0.36 |
| IfElse | 1.598 | +41.35% | +19.29% | 1.73 |

### VariantAltHotGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.585 | fastest | -15.26% | 0.22 |
| Sequential | 0.586 | +0.09% | -15.19% | 0.20 |
| **PatterniaPipe** | 0.691 | +18.01% | - | 0.92 |
| StdVisit | 0.746 | +27.49% | +8.04% | 0.43 |

### VariantAltHot

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.478 | fastest | -8.77% | 0.39 |
| StdVisit | 0.519 | +8.65% | -0.87% | 0.30 |
| **PatterniaPipe** | 0.524 | +9.61% | - | 0.34 |
| Sequential | 0.638 | +33.59% | +21.88% | 1.55 |

### PacketMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.238 | fastest | -7.52% | 0.18 |
| **PatterniaPipe** | 1.339 | +8.13% | - | 0.23 |

### PacketMixedHeavyBind

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.463 | fastest | -2.38% | 2.19 |
| **PatterniaPipe** | 1.498 | +2.44% | - | 0.37 |

### VariantMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 0.780 | fastest | -1.79% | 0.41 |
| SwitchIndex | 0.783 | +0.41% | -1.39% | 0.36 |
| **PatterniaPipe** | 0.794 | +1.82% | - | 0.28 |
| Sequential | 0.903 | +15.78% | +13.71% | 0.35 |

