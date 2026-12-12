| # | case | arm | stamp | NOPM | probe syncs/2 s | p50 ms NO/PAY · p99 ms NO/PAY/OS/DEL/SL | runs | by volume | >15 s | max run ms | lost ticks | in-run c/s | outside c/s |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | DBC01 | A | 20261211-204834 | 47,011 | 25637 | 4.2/1.1 · 87/53/63/93/52 | 39 | 0 | 1 | 19292 | 1 | 1373 | 3168 |
| 2 | DBC01 | B | 20261211-210054 | 39,780 | 13460 | 8.2/1.1 · 111/67/74/116/65 | 39 | 0 | 1 | 20373 | 1 | 1192 | 2625 |
| 3 | DBC01 | T | 20261211-211317 | 35,074 | 2915 | 12.6/1.7 · 116/70/72/127/61 | 40 | 0 | 0 | 14915 | 0 | 1095 | 2153 |
| 4 | DBC01 | B | 20261211-212544 | 39,840 | 2906 | 9.4/1.1 · 103/64/66/115/61 | 41 | 0 | 0 | 14825 | 0 | 1215 | 2617 |
| 5 | DBC01 | T | 20261211-213815 | 34,389 | 3802 | 12.7/1.8 · 107/64/67/111/64 | 40 | 0 | 0 | 14169 | 0 | 1014 | 2370 |
| 6 | DBC01 | A | 20261211-215039 | 36,148 | 4240 | 12.5/1.3 · 117/67/72/122/67 | 39 | 0 | 1 | 15324 | 1 | 1079 | 2297 |
| 7 | DBC01 | T | 20261211-220305 | 34,572 | 10766 | 12.7/1.7 · 107/64/72/113/63 | 38 | 0 | 2 | 18263 | 2 | 1026 | 2219 |
| 8 | DBC01 | A | 20261211-221533 | 34,713 | 4150 | 12.7/1.9 · 100/61/63/104/55 | 39 | 0 | 1 | 16245 | 1 | 994 | 2368 |
| 9 | DBC01 | B | 20261211-222757 | 34,049 | 3023 | 12.7/1.9 · 104/63/67/116/59 | 40 | 0 | 0 | 13831 | 0 | 1019 | 2306 |
| 10 | DBC02 | A | 20261211-224021 | 67,405 | 4413 | 2.0/2.0 · 46/41/35/48/33 | 41 | 0 | 0 | 14338 | 0 | 2213 | 3814 |
| 11 | DBC02 | B | 20261211-225250 | 64,396 | 4514 | 2.0/2.0 · 44/40/32/46/32 | 41 | 0 | 0 | 14213 | 0 | 2086 | 3781 |
| 12 | DBC02 | B | 20261211-230520 | 65,492 | 3373 | 2.0/2.0 · 43/40/32/45/29 | 40 | 0 | 0 | 13501 | 0 | 2163 | 3386 |
| 13 | DBC02 | A | 20261211-231748 | 62,463 | 5047 | 2.1/2.0 · 45/41/33/46/33 | 41 | 0 | 0 | 13855 | 0 | 2038 | 3490 |
| 14 | DBC02 | A | 20261211-233021 | 63,057 | 3366 | 2.1/2.0 · 44/41/33/45/32 | 41 | 0 | 0 | 12993 | 0 | 2087 | 3470 |
| 15 | DBC02 | B | 20261211-234248 | 67,971 | 4567 | 2.0/2.0 · 42/39/29/43/28 | 41 | 0 | 0 | 13241 | 0 | 2276 | 3587 |

DBC01 A: n=3 NOPM [34713, 36148, 47011] median 36,148 spread 12,298 | runs>15s 3 lost ticks 3 by_volume 0 of 117 runs
   new_order p50: [4.2, 12.5, 12.7] median 12.5
   new_order p99: [87.2, 117.2, 100.3] median 100.3
   new_order p99.9: [281.3, 446.7, 325.9] median 325.9
   payment p50: [1.1, 1.3, 1.9] median 1.3
   payment p99: [53.2, 67.4, 61.4] median 61.4
   payment p99.9: [174.1, 235.0, 201.5] median 201.5
   order_status p50: [1.1, 1.2, 1.9] median 1.2
   order_status p99: [62.6, 72.4, 63.4] median 63.4
   order_status p99.9: [212.7, 267.3, 234.2] median 234.2
   delivery p50: [8.0, 13.0, 13.2] median 13.0
   delivery p99: [92.6, 122.0, 103.6] median 103.6
   delivery p99.9: [307.9, 391.5, 501.7] median 391.5
   stock_level p50: [1.1, 1.1, 1.3] median 1.1
   stock_level p99: [52.0, 66.8, 55.0] median 55.0
   stock_level p99.9: [151.7, 281.8, 213.0] median 213.0
DBC01 B: n=3 NOPM [34049, 39780, 39840] median 39,780 spread 5,791 | runs>15s 1 lost ticks 1 by_volume 0 of 120 runs
   new_order p50: [8.2, 9.4, 12.7] median 9.4 | base median 12.5 spread 8.5 delta -3.1
   new_order p99: [110.9, 103.5, 104.5] median 104.5 | base median 100.3 spread 30.0 delta +4.2
   new_order p99.9: [368.8, 379.7, 358.1] median 368.8 | base median 325.9 spread 165.4 delta +42.9
   payment p50: [1.1, 1.1, 1.9] median 1.1 | base median 1.3 spread 0.8 delta -0.1
   payment p99: [67.1, 64.0, 63.0] median 64.0 | base median 61.4 spread 14.2 delta +2.6
   payment p99.9: [242.1, 229.6, 224.3] median 229.6 | base median 201.5 spread 60.8 delta +28.2
   order_status p50: [1.1, 1.1, 1.8] median 1.1 | base median 1.2 spread 0.8 delta -0.1
   order_status p99: [73.8, 66.0, 67.3] median 67.3 | base median 63.4 spread 9.8 delta +3.9
   order_status p99.9: [269.2, 228.0, 224.4] median 228.0 | base median 234.2 spread 54.6 delta -6.2
   delivery p50: [12.7, 12.7, 13.5] median 12.7 | base median 13.0 spread 5.2 delta -0.3
   delivery p99: [116.5, 114.5, 116.1] median 116.1 | base median 103.6 spread 29.5 delta +12.5
   delivery p99.9: [337.6, 463.8, 365.9] median 365.9 | base median 391.5 spread 193.8 delta -25.6
   stock_level p50: [1.1, 1.1, 1.2] median 1.1 | base median 1.1 spread 0.2 delta -0.0
   stock_level p99: [64.5, 61.0, 59.2] median 61.0 | base median 55.0 spread 14.9 delta +6.1
   stock_level p99.9: [226.0, 221.9, 211.7] median 221.9 | base median 213.0 spread 130.0 delta +9.0
   NOPM delta vs base median +3,632 (+10.0 %), base spread 12,298 -> inside base spread or above
DBC01 T: n=3 NOPM [34389, 34572, 35074] median 34,572 spread 685 | runs>15s 2 lost ticks 2 by_volume 0 of 118 runs
   new_order p50: [12.6, 12.7, 12.7] median 12.7 | base median 12.5 spread 8.5 delta +0.2
   new_order p99: [115.5, 106.7, 107.5] median 107.5 | base median 100.3 spread 30.0 delta +7.2
   new_order p99.9: [437.1, 341.3, 428.5] median 428.5 | base median 325.9 spread 165.4 delta +102.5
   payment p50: [1.7, 1.8, 1.7] median 1.7 | base median 1.3 spread 0.8 delta +0.4
   payment p99: [69.6, 63.8, 64.3] median 64.3 | base median 61.4 spread 14.2 delta +2.8
   payment p99.9: [232.6, 207.5, 242.0] median 232.6 | base median 201.5 spread 60.8 delta +31.1
   order_status p50: [1.7, 1.8, 1.6] median 1.7 | base median 1.2 spread 0.8 delta +0.4
   order_status p99: [72.3, 66.9, 71.9] median 71.9 | base median 63.4 spread 9.8 delta +8.5
   order_status p99.9: [220.1, 230.1, 252.2] median 230.1 | base median 234.2 spread 54.6 delta -4.1
   delivery p50: [13.1, 13.2, 13.1] median 13.1 | base median 13.0 spread 5.2 delta +0.1
   delivery p99: [127.0, 110.6, 112.7] median 112.7 | base median 103.6 spread 29.5 delta +9.1
   delivery p99.9: [454.8, 450.2, 423.6] median 450.2 | base median 391.5 spread 193.8 delta +58.7
   stock_level p50: [1.2, 1.3, 1.2] median 1.2 | base median 1.1 spread 0.2 delta +0.1
   stock_level p99: [61.2, 64.0, 62.5] median 62.5 | base median 55.0 spread 14.9 delta +7.6
   stock_level p99.9: [207.9, 216.2, 239.1] median 216.2 | base median 213.0 spread 130.0 delta +3.2
   NOPM delta vs base median -1,576 (-4.4 %), base spread 12,298 -> inside base spread or above
DBC02 A: n=3 NOPM [62463, 63057, 67405] median 63,057 spread 4,942 | runs>15s 0 lost ticks 0 by_volume 0 of 123 runs
   new_order p50: [2.0, 2.1, 2.1] median 2.1
   new_order p99: [45.8, 44.7, 43.8] median 44.7
   new_order p99.9: [211.5, 186.2, 213.9] median 211.5
   payment p50: [2.0, 2.0, 2.0] median 2.0
   payment p99: [40.7, 40.7, 40.5] median 40.7
   payment p99.9: [166.3, 156.7, 155.3] median 156.7
   order_status p50: [1.0, 1.0, 1.0] median 1.0
   order_status p99: [35.1, 33.3, 32.6] median 33.3
   order_status p99.9: [128.2, 96.3, 116.7] median 116.7
   delivery p50: [2.1, 2.7, 2.8] median 2.7
   delivery p99: [47.9, 46.2, 45.4] median 46.2
   delivery p99.9: [206.1, 193.8, 224.4] median 206.1
   stock_level p50: [1.0, 1.0, 1.0] median 1.0
   stock_level p99: [32.7, 33.3, 31.7] median 32.7
   stock_level p99.9: [103.2, 87.6, 106.1] median 103.2
DBC02 B: n=3 NOPM [64396, 65492, 67971] median 65,492 spread 3,575 | runs>15s 0 lost ticks 0 by_volume 0 of 122 runs
   new_order p50: [2.0, 2.0, 2.0] median 2.0 | base median 2.1 spread 0.1 delta -0.0
   new_order p99: [43.6, 42.8, 41.5] median 42.8 | base median 44.7 spread 2.1 delta -1.9
   new_order p99.9: [267.1, 170.6, 210.9] median 210.9 | base median 211.5 spread 27.7 delta -0.6
   payment p50: [2.0, 2.0, 2.0] median 2.0 | base median 2.0 spread 0.0 delta -0.0
   payment p99: [40.2, 39.7, 39.3] median 39.7 | base median 40.7 spread 0.2 delta -1.0
   payment p99.9: [185.4, 141.0, 152.3] median 152.3 | base median 156.7 spread 11.0 delta -4.4
   order_status p50: [1.0, 1.0, 1.0] median 1.0 | base median 1.0 spread 0.0 delta -0.0
   order_status p99: [31.8, 32.1, 28.6] median 31.8 | base median 33.3 spread 2.5 delta -1.5
   order_status p99.9: [114.6, 96.1, 112.5] median 112.5 | base median 116.7 spread 31.9 delta -4.2
   delivery p50: [2.4, 2.4, 2.1] median 2.4 | base median 2.7 spread 0.7 delta -0.4
   delivery p99: [45.6, 45.0, 43.0] median 45.0 | base median 46.2 spread 2.5 delta -1.2
   delivery p99.9: [272.6, 199.8, 200.1] median 200.1 | base median 206.1 spread 30.6 delta -6.0
   stock_level p50: [1.0, 1.0, 1.0] median 1.0 | base median 1.0 spread 0.0 delta +0.0
   stock_level p99: [31.6, 29.0, 28.2] median 29.0 | base median 32.7 spread 1.6 delta -3.7
   stock_level p99.9: [111.8, 97.6, 95.1] median 97.6 | base median 103.2 spread 18.4 delta -5.6
   NOPM delta vs base median +2,435 (+3.9 %), base spread 4,942 -> inside base spread or above
