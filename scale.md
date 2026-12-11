# Patternia Benchmark Report

- Source: `bench_results/ptn_bench_scale.json`
- Scenarios: `4`
- Patternia fastest: `1/4`
- Average Patternia gap vs fastest: `+1.90%`
- Largest Patternia gap: `ScaleN4` `+3.98%` vs `SwitchIndex`

## Patternia Focus

| Scenario | Patternia impl | Rank | Patternia mean (ns) | Fastest | Fastest mean (ns) | Gap vs fastest | Patternia CV % | Status |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ScaleN4 | PatterniaPipe | 2/3 | 0.937 | SwitchIndex | 0.901 | +3.98% | 0.24 | close |
| ScaleN16 | PatterniaPipe | 2/3 | 0.943 | SwitchIndex | 0.911 | +3.47% | 1.84 | close |
| ScaleN32 | PatterniaPipe | 2/3 | 0.904 | SwitchIndex | 0.903 | +0.15% | 0.64 | close |
| ScaleN8 | PatterniaPipe | 1/3 | 0.817 | PatterniaPipe | 0.817 | +0.00% | 0.27 | fastest |

---

## Per-Scenario Details
### ScaleN4

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.901 | fastest | -3.83% | 0.70 |
| **PatterniaPipe** | 0.937 | +3.98% | - | 0.24 |
| StdVisit | 0.954 | +5.95% | +1.90% | 0.63 |

### ScaleN16

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.911 | fastest | -3.35% | 0.84 |
| **PatterniaPipe** | 0.943 | +3.47% | - | 1.84 |
| StdVisit | 3.241 | +255.61% | +243.70% | 30.25 |

### ScaleN32

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| SwitchIndex | 0.903 | fastest | -0.14% | 0.19 |
| **PatterniaPipe** | 0.904 | +0.15% | - | 0.64 |
| StdVisit | 7.921 | +777.58% | +776.31% | 3.97 |

### ScaleN8

| Impl | Mean (ns) | vs fastest | vs Patternia | CV % |
|---|---:|---:|---:|---:|
| **PatterniaPipe** | 0.817 | fastest | - | 0.27 |
| StdVisit | 0.852 | +4.26% | +4.26% | 0.56 |
| SwitchIndex | 0.936 | +14.52% | +14.52% | 0.61 |

