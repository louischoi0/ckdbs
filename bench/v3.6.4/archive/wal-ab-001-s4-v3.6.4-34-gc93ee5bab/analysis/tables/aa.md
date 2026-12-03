| group | A1 | A2 | A/A interval (low to high) | width, of the lower | B | B against the interval | B against A1, A2 |
|---|---|---|---|---|---|---|---|
| c1 (1 cores, `group`) | 2,558 tps | 2,668 tps | 2,558 to 2,668 tps | 4.3 % | 2,685 tps | above by 15.2 % of the interval width | +5.0 %, +0.6 % |
| c2 (2 cores, `group`) | 3,177 tps | 3,193 tps | 3,177 to 3,193 tps | 0.5 % | 3,562 tps | above by 2347.4 % of the interval width | +12.1 %, +11.6 % |
| c4 (4 cores, `group`) | 4,580 tps | 3,493 tps | 3,493 to 4,580 tps | 31.1 % | 3,161 tps | below by 30.5 % of the interval width | -31.0 %, -9.5 % |
| c8 (8 cores, `group`) | 2,788 tps | 1,416 tps | 1,416 to 2,788 tps | 97.0 % | 1,411 tps | below by 0.4 % of the interval width | -49.4 %, -0.4 % |
| c4s (4 cores, `strict`) | 1,934 tps | no A2 (cut by the plan) | no interval | - | 1,555 tps | not readable against an interval | -19.6 % against the one A |
| c4r (4 cores, `relaxed`) | 5,079 tps | no A2 (cut by the plan) | no interval | - | 4,159 tps | not readable against an interval | -18.1 % against the one A |
