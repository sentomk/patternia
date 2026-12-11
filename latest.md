# Patternia Benchmark Report

- Source: `bench_results/ptn_bench.json`
- Scenarios: `8`
- Patternia fastest: `3/8`
- Average Patternia gap vs fastest: `+6.61%`
- Largest Patternia gap: `VariantAltHotGuarded` `+19.90%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| VariantAltHotGuarded | PatterniaPipe | 3/4 | 0.935 | SwitchIndex | 0.780 | +19.90% | 0.69 | watch |
| ProtocolRouter | PatterniaPipe | 2/4 | 1.709 | StdVisit | 1.494 | +14.34% | 0.62 | watch |
| PacketMixedHeavyBind | PatterniaPipe | 2/2 | 1.708 | Switch | 1.498 | +14.00% | 0.66 | watch |
| VariantMixedGuarded | PatterniaPipe | 3/4 | 1.425 | SwitchIndex | 1.372 | +3.91% | 0.47 | close |
| VariantAltHot | PatterniaPipe | 2/4 | 0.623 | Sequential | 0.619 | +0.69% | 0.55 | close |
| CommandParser | PatterniaPipe | 1/4 | 1.334 | PatterniaPipe | 1.334 | +0.00% | 0.72 | fastest |
| PacketMixed | PatterniaPipe | 1/2 | 1.531 | PatterniaPipe | 1.531 | +0.00% | 0.61 | fastest |
| VariantMixed | PatterniaPipe | 1/4 | 0.933 | PatterniaPipe | 0.933 | +0.00% | 0.67 | fastest |

---

## Per-Scenario Details
### VariantAltHotGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.780 | fastest | -16.60% | 0.26 |
| Sequential | 0.780 | +0.05% | -16.56% | 0.61 |
| **PatterniaPipe** | 0.935 | +19.90% | - | 0.69 |
| StdVisit | 0.991 | +27.10% | +6.01% | 0.17 |

### ProtocolRouter

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 1.494 | fastest | -12.54% | 0.62 |
| **PatterniaPipe** | 1.709 | +14.34% | - | 0.62 |
| IfElse | 2.249 | +50.47% | +31.59% | 1.29 |
| Switch | 2.370 | +58.59% | +38.70% | 0.27 |

### PacketMixedHeavyBind

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Switch | 1.498 | fastest | -12.28% | 0.69 |
| **PatterniaPipe** | 1.708 | +14.00% | - | 0.66 |

### VariantMixedGuarded

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 1.372 | fastest | -3.77% | 0.78 |
| Sequential | 1.377 | +0.41% | -3.38% | 0.56 |
| **PatterniaPipe** | 1.425 | +3.91% | - | 0.47 |
| StdVisit | 1.453 | +5.93% | +1.94% | 0.28 |

### VariantAltHot

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| Sequential | 0.619 | fastest | -0.68% | 0.71 |
| **PatterniaPipe** | 0.623 | +0.69% | - | 0.55 |
| SwitchIndex | 0.623 | +0.75% | +0.06% | 0.15 |
| StdVisit | 0.629 | +1.58% | +0.89% | 0.19 |

### CommandParser

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 1.334 | fastest | - | 0.72 |
| StdVisit | 1.763 | +32.09% | +32.09% | 0.83 |
| Switch | 1.931 | +44.74% | +44.74% | 0.65 |
| IfElse | 2.184 | +63.64% | +63.64% | 0.86 |

### PacketMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 1.531 | fastest | - | 0.61 |
| Switch | 1.551 | +1.33% | +1.33% | 2.02 |

### VariantMixed

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.933 | fastest | - | 0.67 |
| SwitchIndex | 1.065 | +14.10% | +14.10% | 3.25 |
| StdVisit | 1.122 | +20.18% | +20.18% | 0.59 |
| Sequential | 1.150 | +23.23% | +23.23% | 0.34 |

