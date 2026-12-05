| rep | binary, arm | `ash_interval_ms` | commit wait a commit | device, a write | Delivery completed / queued | NOPM | NewOrder p99 | Payment p99 | OrderStatus p99 | StockLevel p99 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| AP5 | A, arm P | 100 ms | 2,232 µs | 2.964 ms | 0.968 | 89,552 NOPM | 22.32 ms | 26.45 ms | 14.48 ms | 12.12 ms |
| A4 | A, arm M | 100 ms | 2,509 µs | 2.992 ms | 0.908 | 86,890 NOPM | 22.58 ms | 26.73 ms | 16.87 ms | 12.69 ms |
| B1 | B, arm M | 1,000 ms | 2,557 µs | 3.241 ms | 0.986 | 90,800 NOPM | 22.50 ms | 25.41 ms | 16.98 ms | 12.68 ms |
| A1 | A, arm M | 1,000 ms | 2,596 µs | 3.099 ms | 0.899 | 86,850 NOPM | 22.49 ms | 26.87 ms | 15.49 ms | 13.38 ms |
| B4 | B, arm M | 100 ms | 2,639 µs | 3.296 ms | 0.991 | 85,849 NOPM | 23.38 ms | 30.70 ms | 16.94 ms | 14.51 ms |
| A3 | A, arm M | 1,000 ms | 2,669 µs | 3.328 ms | 0.921 | 85,695 NOPM | 22.99 ms | 26.12 ms | 16.92 ms | 13.69 ms |
| A2 | A, arm M | 100 ms | 2,675 µs | 3.231 ms | 0.902 | 84,249 NOPM | 23.25 ms | 28.54 ms | 17.32 ms | 13.73 ms |
| B3 | B, arm M | 1,000 ms | 2,685 µs | 3.267 ms | 0.995 | 87,324 NOPM | 25.00 ms | 27.62 ms | 17.15 ms | 13.71 ms |
| B2 | B, arm M | 100 ms | 2,834 µs | 3.449 ms | 0.993 | 83,327 NOPM | 25.18 ms | 30.86 ms | 16.39 ms | 13.91 ms |
| AP6 | A, arm P | 100 ms | 2,868 µs | 3.842 ms | 0.999 | 83,720 NOPM | 25.00 ms | 27.63 ms | 20.28 ms | 15.45 ms |

Spearman rank correlation, all ten reps (n = 10):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +0.90 | +0.83 | +0.70 | -0.71 | -0.50 |
| Payment | +0.64 | +0.43 | +0.32 | -0.71 | -0.15 |
| OrderStatus | +0.60 | +0.49 | +0.42 | -0.24 | -0.43 |
| StockLevel | +0.85 | +0.79 | +0.52 | -0.81 | -0.33 |
| (commit wait a commit) | +1.00 | +0.84 | +0.58 | -0.76 | -0.50 |

Spearman rank correlation, the opening commit's six (arm M and arm P) (n = 6):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +0.94 | +0.89 | +0.26 | -0.94 | -0.60 |
| Payment | +0.60 | +0.31 | -0.26 | -0.60 | -0.37 |
| OrderStatus | +0.94 | +0.89 | +0.26 | -0.94 | -0.60 |
| StockLevel | +1.00 | +0.94 | +0.14 | -1.00 | -0.77 |
| (commit wait a commit) | +1.00 | +0.94 | +0.14 | -1.00 | -0.77 |

Spearman rank correlation, the closing commit's four (n = 4):
| p99 of | commit wait a commit | device, a write | Delivery completed / queued | commits a second | lock wait a commit |
| --- | --- | --- | --- | --- | --- |
| NewOrder | +1.00 | +0.80 | +0.80 | -0.80 | +0.40 |
| Payment | +0.80 | +1.00 | +0.40 | -1.00 | +0.80 |
| OrderStatus | -0.40 | -0.80 | +0.20 | +0.80 | -0.60 |
| StockLevel | +0.40 | +0.80 | +0.20 | -0.80 | +1.00 |
| (commit wait a commit) | +1.00 | +0.80 | +0.80 | -0.80 | +0.40 |

