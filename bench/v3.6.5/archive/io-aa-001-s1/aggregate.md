| mode | qd | backend | reps | rate min-max | rate median | p0 | p25 | p50 | p90 | p99 | p99.9 | max | CPU a read | device reads / read |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| buffered | 1 | threads | 3 runs | 5,665-5,732 reads/s | 5,692 reads/s | 4.9 µs | 127.0 µs | 156.0 µs | 271.1 µs | 345.1 µs | 1,090.0 µs | 1,887.9 µs | 13.38 µs | 0.998 reads |
| buffered | 1 | ring | 3 runs | 7,846-8,229 reads/s | 8,046 reads/s | 0.7 µs | 105.8 µs | 108.0 µs | 155.5 µs | 258.6 µs | 1,054.8 µs | 1,905.8 µs | 3.89 µs | 0.998 reads |
| buffered | 4 | threads | 3 runs | 26,222-27,026 reads/s | 26,512 reads/s | 1.8 µs | 111.2 µs | 127.5 µs | 218.8 µs | 351.5 µs | 1,354.1 µs | 4,474.9 µs | 8.02 µs | 0.990 reads |
| buffered | 4 | ring | 3 runs | 30,415-30,805 reads/s | 30,443 reads/s | 0.6 µs | 103.5 µs | 113.5 µs | 177.6 µs | 293.9 µs | 1,275.6 µs | 1,874.4 µs | 3.26 µs | 0.989 reads |
| buffered | 8 | threads | 3 runs | 30,065-30,983 reads/s | 30,633 reads/s | 3.5 µs | 217.0 µs | 242.7 µs | 315.6 µs | 852.1 µs | 1,789.3 µs | 10,927.8 µs | 5.13 µs | 0.988 reads |
| buffered | 8 | ring | 3 runs | 53,605-54,568 reads/s | 53,749 reads/s | 0.6 µs | 109.2 µs | 128.1 µs | 206.0 µs | 680.2 µs | 1,639.1 µs | 3,317.6 µs | 2.91 µs | 0.979 reads |
| buffered | 16 | threads | 3 runs | 30,632-30,947 reads/s | 30,668 reads/s | 165.2 µs | 460.0 µs | 496.2 µs | 584.0 µs | 1,477.9 µs | 2,097.7 µs | 5,901.6 µs | 5.01 µs | 0.988 reads |
| buffered | 16 | ring | 3 runs | 77,856-83,750 reads/s | 80,434 reads/s | 0.5 µs | 138.7 µs | 173.6 µs | 282.1 µs | 1,054.9 µs | 1,741.6 µs | 3,427.4 µs | 2.79 µs | 0.970 reads |
| buffered | 32 | threads | 3 runs | 30,642-31,977 reads/s | 30,993 reads/s | 341.9 µs | 949.8 µs | 994.6 µs | 1,096.9 µs | 2,320.4 µs | 2,718.2 µs | 13,486.5 µs | 4.98 µs | 0.988 reads |
| buffered | 32 | ring | 3 runs | 110,223-140,702 reads/s | 119,306 reads/s | 0.6 µs | 165.3 µs | 216.5 µs | 400.1 µs | 1,470.3 µs | 1,890.1 µs | 2,929.6 µs | 2.66 µs | 0.954 reads |
| direct | 1 | threads | 3 runs | 6,007-6,367 reads/s | 6,161 reads/s | 47.1 µs | 119.2 µs | 132.9 µs | 249.1 µs | 334.6 µs | 1,842.1 µs | 4,902.2 µs | 10.23 µs | 1.023 reads |
| direct | 1 | ring | 3 runs | 8,144-8,301 reads/s | 8,149 reads/s | 43.3 µs | 104.2 µs | 106.3 µs | 153.7 µs | 250.0 µs | 1,055.9 µs | 1,724.4 µs | 1.62 µs | 1.000 reads |
| direct | 4 | threads | 3 runs | 27,631-28,037 reads/s | 28,015 reads/s | 41.8 µs | 107.9 µs | 120.1 µs | 202.0 µs | 326.4 µs | 1,334.2 µs | 3,162.9 µs | 4.92 µs | 1.000 reads |
| direct | 4 | ring | 3 runs | 30,790-31,180 reads/s | 30,838 reads/s | 38.8 µs | 101.1 µs | 110.9 µs | 175.8 µs | 270.3 µs | 1,204.4 µs | 1,832.2 µs | 1.24 µs | 1.000 reads |
| direct | 8 | threads | 3 runs | 30,489-31,198 reads/s | 31,035 reads/s | 64.1 µs | 214.5 µs | 240.1 µs | 309.9 µs | 831.6 µs | 1,793.8 µs | 5,399.3 µs | 2.76 µs | 1.000 reads |
| direct | 8 | ring | 3 runs | 53,768-54,554 reads/s | 54,046 reads/s | 36.5 µs | 106.8 µs | 125.9 µs | 203.8 µs | 669.5 µs | 1,576.3 µs | 1,890.4 µs | 1.09 µs | 1.000 reads |
| direct | 16 | threads | 3 runs | 30,750-31,210 reads/s | 31,126 reads/s | 182.9 µs | 454.2 µs | 487.9 µs | 569.9 µs | 1,487.1 µs | 2,068.9 µs | 26,104.7 µs | 2.71 µs | 1.000 reads |
| direct | 16 | ring | 3 runs | 76,258-84,750 reads/s | 81,455 reads/s | 39.7 µs | 132.3 µs | 163.0 µs | 271.7 µs | 1,082.4 µs | 1,751.5 µs | 6,582.0 µs | 0.99 µs | 1.000 reads |
| direct | 32 | threads | 3 runs | 31,161-32,417 reads/s | 31,296 reads/s | 617.8 µs | 935.2 µs | 978.2 µs | 1,083.5 µs | 2,266.7 µs | 2,653.1 µs | 23,215.4 µs | 2.71 µs | 1.000 reads |
| direct | 32 | ring | 3 runs | 113,803-125,783 reads/s | 117,026 reads/s | 41.6 µs | 173.9 µs | 218.5 µs | 401.9 µs | 1,510.0 µs | 1,899.9 µs | 5,708.7 µs | 0.93 µs | 1.000 reads |

| mode | qd | threads rate max | ring rate min | ring / threads (medians) | outside the spread |
|---|---|---|---|---|---|
| buffered | 1 | 5,732 reads/s | 7,846 reads/s | 1.41x | ring above |
| buffered | 4 | 27,026 reads/s | 30,415 reads/s | 1.15x | ring above |
| buffered | 8 | 30,983 reads/s | 53,605 reads/s | 1.75x | ring above |
| buffered | 16 | 30,947 reads/s | 77,856 reads/s | 2.62x | ring above |
| buffered | 32 | 31,977 reads/s | 110,223 reads/s | 3.85x | ring above |
| direct | 1 | 6,367 reads/s | 8,144 reads/s | 1.32x | ring above |
| direct | 4 | 28,037 reads/s | 30,790 reads/s | 1.10x | ring above |
| direct | 8 | 31,198 reads/s | 53,768 reads/s | 1.74x | ring above |
| direct | 16 | 31,210 reads/s | 76,258 reads/s | 2.62x | ring above |
| direct | 32 | 32,417 reads/s | 113,803 reads/s | 3.74x | ring above |

short reads: 0 cells: 60
