# Patternia Benchmark Report

- Source: `bench_results/ptn_bench_scale.json`
- Scenarios: `4`
- Patternia fastest: `0/4`
- Average Patternia gap vs fastest: `+7.18%`
- Largest Patternia gap: `ScaleN4` `+15.41%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ScaleN4 | PatterniaPipe | 3/3 | 0.652 | SwitchIndex | 0.565 | +15.41% | 0.36 | watch |
| ScaleN8 | PatterniaPipe | 3/3 | 0.775 | StdVisit | 0.693 | +11.93% | 0.10 | watch |
| ScaleN32 | PatterniaPipe | 2/3 | 0.661 | SwitchIndex | 0.652 | +1.26% | 3.76 | close |
| ScaleN16 | PatterniaPipe | 2/3 | 0.554 | SwitchIndex | 0.554 | +0.11% | 0.91 | close |

---

## Per-Scenario Details
### ScaleN4

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.565 | fastest | -13.35% | 0.41 |
| StdVisit | 0.639 | +13.10% | -2.00% | 0.48 |
| **PatterniaPipe** | 0.652 | +15.41% | - | 0.36 |

### ScaleN8

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 0.693 | fastest | -10.66% | 0.32 |
| SwitchIndex | 0.774 | +11.79% | -0.12% | 0.28 |
| **PatterniaPipe** | 0.775 | +11.93% | - | 0.10 |

### ScaleN32

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.652 | fastest | -1.25% | 1.65 |
| **PatterniaPipe** | 0.661 | +1.26% | - | 3.76 |
| StdVisit | 1.565 | +139.83% | +136.84% | 0.35 |

### ScaleN16

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.554 | fastest | -0.11% | 0.20 |
| **PatterniaPipe** | 0.554 | +0.11% | - | 0.91 |
| StdVisit | 1.600 | +189.02% | +188.70% | 0.46 |

