# Patternia Benchmark Report

- Source: `bench_results/ptn_bench_scale.json`
- Scenarios: `4`
- Patternia fastest: `2/4`
- Average Patternia gap vs fastest: `+6.64%`
- Largest Patternia gap: `ScaleN4` `+14.58%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ScaleN4 | PatterniaPipe | 3/3 | 0.651 | SwitchIndex | 0.568 | +14.58% | 0.36 | watch |
| ScaleN8 | PatterniaPipe | 3/3 | 0.777 | StdVisit | 0.693 | +11.99% | 0.14 | watch |
| ScaleN16 | PatterniaPipe | 1/3 | 0.553 | PatterniaPipe | 0.553 | +0.00% | 0.24 | fastest |
| ScaleN32 | PatterniaPipe | 1/3 | 0.660 | PatterniaPipe | 0.660 | +0.00% | 4.45 | fastest |

---

## Per-Scenario Details
### ScaleN4

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.568 | fastest | -12.73% | 0.20 |
| StdVisit | 0.640 | +12.57% | -1.76% | 0.99 |
| **PatterniaPipe** | 0.651 | +14.58% | - | 0.36 |

### ScaleN8

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| StdVisit | 0.693 | fastest | -10.71% | 0.34 |
| SwitchIndex | 0.772 | +11.38% | -0.55% | 0.45 |
| **PatterniaPipe** | 0.777 | +11.99% | - | 0.14 |

### ScaleN16

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.553 | fastest | - | 0.24 |
| SwitchIndex | 0.555 | +0.33% | +0.33% | 0.24 |
| StdVisit | 1.604 | +190.08% | +190.08% | 0.79 |

### ScaleN32

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.660 | fastest | - | 4.45 |
| SwitchIndex | 0.669 | +1.41% | +1.41% | 2.00 |
| StdVisit | 1.564 | +136.99% | +136.99% | 0.38 |

