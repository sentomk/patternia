# Patternia Benchmark Report

- Source: `bench_results/ptn_bench_scale.json`
- Scenarios: `4`
- Patternia fastest: `1/4`
- Average Patternia gap vs fastest: `+1.31%`
- Largest Patternia gap: `ScaleN4` `+4.62%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ScaleN4 | PatterniaPipe | 2/3 | 0.939 | SwitchIndex | 0.897 | +4.62% | 0.61 | close |
| ScaleN16 | PatterniaPipe | 2/3 | 0.914 | SwitchIndex | 0.911 | +0.35% | 0.89 | close |
| ScaleN32 | PatterniaPipe | 2/3 | 0.905 | SwitchIndex | 0.903 | +0.28% | 0.32 | close |
| ScaleN8 | PatterniaPipe | 1/3 | 0.820 | PatterniaPipe | 0.820 | +0.00% | 0.48 | fastest |

---

## Per-Scenario Details
### ScaleN4

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.897 | fastest | -4.41% | 0.46 |
| **PatterniaPipe** | 0.939 | +4.62% | - | 0.61 |
| StdVisit | 0.954 | +6.25% | +1.56% | 0.22 |

### ScaleN16

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.911 | fastest | -0.35% | 0.86 |
| **PatterniaPipe** | 0.914 | +0.35% | - | 0.89 |
| StdVisit | 5.032 | +452.36% | +450.45% | 15.71 |

### ScaleN32

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.903 | fastest | -0.28% | 0.27 |
| **PatterniaPipe** | 0.905 | +0.28% | - | 0.32 |
| StdVisit | 6.771 | +650.05% | +647.98% | 6.38 |

### ScaleN8

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.820 | fastest | - | 0.48 |
| StdVisit | 0.854 | +4.12% | +4.12% | 0.64 |
| SwitchIndex | 0.936 | +14.10% | +14.10% | 0.25 |

