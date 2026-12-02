Median over the passes [min, max] (scenario 5: 5 passes; a row is a commit there):

| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 5 | 1,753 [1,431, 1,997] rows/s | 2,281 [2,068, 2,344] us | 18,974 [17,976, 21,372] us | 228.5 [227.0, 232.7] us | 7,787 [7,705, 7,916] B | 2,548 [2,140, 3,455] us |
| S5_1 | group | B | 5 | 2,029 [1,693, 2,152] rows/s | 2,149 [2,062, 2,197] us | 18,098 [16,222, 19,720] us | 229.3 [228.3, 234.7] us | 5,598 [5,569, 5,721] B | 2,142 [1,538, 2,954] us |
| S5_1 | strict | A | 5 | 1,608 [1,385, 1,622] rows/s | 2,670 [2,659, 2,850] us | 23,170 [22,835, 26,159] us | 229.9 [229.5, 233.9] us | 7,787 [7,776, 7,924] B | 392 [385, 495] us |
| S5_1 | strict | B | 5 | 1,619 [1,411, 1,672] rows/s | 2,737 [2,632, 2,821] us | 22,827 [22,341, 26,618] us | 233.8 [232.1, 236.1] us | 5,666 [5,649, 5,794] B | 382 [361, 474] us |
| S5_4 | group | A | 5 | 2,416 [2,036, 2,589] rows/s | 1,119 [1,058, 1,154] us | 17,453 [14,246, 19,473] us | 332.5 [330.6, 337.1] us | 8,093 [8,051, 8,128] B | 2,562 [2,324, 3,185] us |
| S5_4 | group | B | 5 | 2,634 [2,354, 3,146] rows/s | 1,068 [1,002, 1,189] us | 17,151 [14,059, 18,150] us | 333.1 [330.5, 339.3] us | 5,934 [5,898, 6,017] B | 2,265 [1,744, 2,626] us |
| S5_4 | strict | A | 5 | 2,049 [1,778, 2,212] rows/s | 1,379 [1,318, 1,415] us | 18,890 [18,675, 20,644] us | 346.6 [343.5, 351.6] us | 8,032 [7,999, 8,075] B | 1,923 [1,634, 2,253] us |
| S5_4 | strict | B | 5 | 2,221 [1,616, 2,366] rows/s | 1,430 [1,340, 1,474] us | 18,389 [16,131, 21,788] us | 347.7 [345.5, 357.4] us | 5,944 [5,913, 6,100] B | 1,617 [1,485, 2,556] us |
| W16 insert | group | A | 3 | 4,397 [4,368, 4,422] rows/s | 254 [251, 257] us | 15,719 [15,685, 15,728] us | 14.5 [14.5, 14.5] us | 349 [338, 349] B | 801 [801, 804] us |
| W16 insert | group | B | 3 | 4,512 [4,408, 4,890] rows/s | 267 [251, 281] us | 13,887 [13,498, 14,148] us | 14.5 [11.0, 14.5] us | 274 [274, 275] B | 741 [527, 800] us |
| W16 insert | strict | A | 3 | 2,518 [2,144, 3,072] rows/s | 581 [574, 587] us | 16,093 [11,796, 16,485] us | 11.5 [11.0, 12.5] us | 351 [351, 351] B | 385 [314, 454] us |
| W16 insert | strict | B | 3 | 3,147 [2,824, 3,202] rows/s | 561 [503, 579] us | 12,757 [11,765, 16,180] us | 11.5 [11.0, 12.5] us | 275 [275, 276] B | 306 [301, 343] us |
| W16 update | group | A | 3 | 4,520 [4,468, 4,826] rows/s | 250 [248, 252] us | 14,109 [13,840, 15,648] us | 15.5 [15.0, 15.5] us | 312 [312, 313] B | 782 [738, 804] us |
| W16 update | group | B | 3 | 4,435 [4,303, 5,343] rows/s | 253 [247, 283] us | 15,695 [5,678, 15,704] us | 16.0 [13.0, 16.5] us | 248 [245, 249] B | 811 [545, 814] us |
| W16 update | strict | A | 3 | 2,479 [2,436, 3,195] rows/s | 495 [491, 595] us | 13,067 [12,831, 15,904] us | 13.0 [12.5, 14.0] us | 318 [316, 318] B | 391 [301, 398] us |
| W16 update | strict | B | 3 | 3,158 [2,795, 3,205] rows/s | 502 [495, 587] us | 12,799 [12,713, 13,526] us | 12.5 [12.5, 14.0] us | 252 [252, 252] B | 305 [301, 345] us |
| W64 insert | group | A | 3 | 5,915 [4,949, 6,158] rows/s | 245 [243, 278] us | 12,542 [12,471, 12,624] us | 13.5 [13.5, 14.0] us | 423 [423, 424] B | 582 [573, 662] us |
| W64 insert | group | B | 3 | 5,039 [4,612, 5,842] rows/s | 279 [248, 303] us | 12,523 [10,940, 12,773] us | 13.5 [11.5, 15.0] us | 303 [302, 303] B | 588 [515, 705] us |
| W64 insert | strict | A | 3 | 3,132 [3,053, 3,165] rows/s | 526 [495, 532] us | 11,886 [11,812, 13,398] us | 11.5 [11.0, 11.5] us | 425 [424, 425] B | 308 [305, 316] us |
| W64 insert | strict | B | 3 | 3,053 [3,047, 3,164] rows/s | 559 [466, 561] us | 12,019 [11,802, 13,199] us | 12.0 [11.0, 12.0] us | 304 [304, 304] B | 316 [305, 317] us |
| W64 update | group | A | 3 | 6,191 [5,830, 6,340] rows/s | 242 [236, 246] us | 11,253 [11,153, 12,585] us | 14.5 [14.0, 14.5] us | 396 [395, 403] B | 579 [555, 609] us |
| W64 update | group | B | 3 | 6,109 [5,824, 6,119] rows/s | 245 [242, 248] us | 11,280 [11,172, 11,569] us | 14.5 [14.0, 14.5] us | 249 [244, 254] B | 575 [568, 602] us |
| W64 update | strict | A | 3 | 3,118 [3,090, 3,142] rows/s | 508 [502, 574] us | 13,259 [11,836, 13,532] us | 13.0 [12.5, 13.0] us | 414 [414, 414] B | 308 [306, 312] us |
| W64 update | strict | B | 3 | 3,130 [3,107, 3,863] rows/s | 497 [474, 593] us | 13,146 [7,244, 13,393] us | 12.5 [12.0, 12.5] us | 261 [261, 261] B | 308 [247, 310] us |
| W256 insert | group | A | 3 | 6,013 [5,223, 13,471] rows/s | 266 [249, 292] us | 10,773 [482, 11,309] us | 11.0 [8.0, 14.5] us | 736 [733, 736] B | 438 [134, 574] us |
| W256 insert | group | B | 3 | 6,139 [5,318, 9,716] rows/s | 265 [248, 285] us | 10,816 [10,443, 11,305] us | 11.5 [9.5, 13.5] us | 441 [440, 441] B | 484 [259, 563] us |
| W256 insert | strict | A | 3 | 2,983 [1,895, 3,128] rows/s | 512 [486, 539] us | 16,049 [12,818, 16,756] us | 12.5 [12.0, 14.5] us | 729 [702, 739] B | 323 [308, 514] us |
| W256 insert | strict | B | 3 | 3,287 [1,777, 7,015] rows/s | 494 [487, 583] us | 12,511 [1,424, 16,880] us | 12.0 [9.5, 14.0] us | 443 [405, 443] B | 293 [132, 549] us |
| W256 update | group | A | 3 | 5,930 [2,621, 12,929] rows/s | 273 [238, 281] us | 11,468 [562, 13,351] us | 15.0 [9.0, 21.5] us | 791 [762, 793] B | 590 [138, 1,345] us |
| W256 update | group | B | 3 | 5,753 [5,497, 5,910] rows/s | 245 [238, 269] us | 11,593 [11,355, 12,578] us | 15.0 [12.5, 15.0] us | 259 [239, 264] B | 584 [507, 603] us |
| W256 update | strict | A | 3 | 2,938 [1,803, 4,928] rows/s | 487 [454, 570] us | 13,354 [5,281, 16,605] us | 12.0 [10.0, 15.0] us | 808 [806, 810] B | 328 [193, 540] us |
| W256 update | strict | B | 3 | 3,209 [2,764, 7,064] rows/s | 507 [476, 513] us | 13,131 [1,352, 15,768] us | 12.5 [11.0, 13.0] us | 282 [246, 282] B | 299 [131, 350] us |
| SP insert | group | A | 3 | 5,800 [4,231, 12,357] rows/s | 272 [260, 308] us | 4,660 [710, 13,940] us | 10.0 [8.0, 16.0] us | 860 [860, 861] B | 328 [140, 747] us |
| SP insert | group | B | 3 | 7,093 [4,332, 12,088] rows/s | 271 [258, 275] us | 11,000 [639, 13,892] us | 13.0 [9.0, 18.0] us | 746 [745, 747] B | 381 [142, 752] us |
| SP insert | strict | A | 3 | 3,227 [2,345, 7,086] rows/s | 496 [443, 526] us | 11,913 [1,154, 17,079] us | 12.0 [11.0, 13.0] us | 860 [860, 860] B | 297 [130, 413] us |
| SP insert | strict | B | 3 | 2,951 [2,505, 3,131] rows/s | 501 [470, 570] us | 12,615 [1,275, 17,108] us | 12.0 [11.0, 13.0] us | 746 [746, 747] B | 327 [307, 386] us |
| SP update | group | A | 3 | 12,753 [4,214, 14,304] rows/s | 263 [247, 268] us | 644 [449, 15,984] us | 9.0 [8.0, 17.0] us | 281 [281, 281] B | 140 [127, 827] us |
| SP update | group | B | 3 | 5,796 [3,996, 14,140] rows/s | 250 [248, 265] us | 11,252 [454, 16,757] us | 15.0 [8.0, 16.0] us | 200 [200, 200] B | 567 [130, 865] us |
| SP update | strict | A | 3 | 2,811 [2,561, 6,995] rows/s | 464 [437, 652] us | 14,111 [1,391, 17,206] us | 13.0 [12.0, 13.0] us | 296 [281, 304] B | 343 [132, 378] us |
| SP update | strict | B | 3 | 3,159 [2,595, 3,751] rows/s | 488 [434, 573] us | 12,062 [1,078, 14,358] us | 14.0 [10.0, 14.0] us | 214 [214, 221] B | 304 [257, 372] us |
| SP update_spilled | group | A | 3 | 12,821 [4,478, 12,974] rows/s | 270 [247, 271] us | 602 [508, 13,840] us | 10.0 [9.0, 17.0] us | 813 [813, 844] B | 143 [130, 763] us |
| SP update_spilled | group | B | 3 | 5,837 [4,012, 11,713] rows/s | 282 [245, 426] us | 4,872 [765, 11,498] us | 16.0 [10.0, 19.0] us | 716 [716, 747] B | 561 [144, 802] us |
| SP update_spilled | strict | A | 3 | 2,990 [2,369, 7,015] rows/s | 524 [417, 644] us | 11,358 [1,242, 16,587] us | 14.0 [11.0, 16.0] us | 829 [813, 837] B | 321 [131, 408] us |
| SP update_spilled | strict | B | 3 | 2,717 [2,382, 6,921] rows/s | 479 [470, 507] us | 13,926 [1,444, 16,586] us | 13.0 [12.0, 15.0] us | 737 [734, 742] B | 353 [132, 405] us |

The client's latency a statement (scenario 5: a transaction), the median over the passes of each quantile:

| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 77 us | 1,162 us | 2,281 us | 15,316 us | 18,974 us | 639,486 us |
| S5_1 | group | B | 77 us | 1,036 us | 2,149 us | 13,864 us | 18,098 us | 390,586 us |
| S5_1 | strict | A | 66 us | 1,343 us | 2,670 us | 16,436 us | 23,170 us | 469,257 us |
| S5_1 | strict | B | 63 us | 1,368 us | 2,737 us | 16,212 us | 22,827 us | 547,726 us |
| S5_4 | group | A | 57 us | 459 us | 1,119 us | 14,071 us | 17,453 us | 1,159,010 us |
| S5_4 | group | B | 55 us | 440 us | 1,068 us | 14,337 us | 17,151 us | 564,837 us |
| S5_4 | strict | A | 52 us | 780 us | 1,379 us | 15,416 us | 18,890 us | 654,967 us |
| S5_4 | strict | B | 53 us | 792 us | 1,430 us | 14,871 us | 18,389 us | 648,259 us |
| W16 insert | group | A | 136 us | 218 us | 254 us | 720 us | 15,719 us | 17,112 us |
| W16 insert | group | B | 133 us | 225 us | 267 us | 1,987 us | 13,887 us | 67,064 us |
| W16 insert | strict | A | 124 us | 404 us | 581 us | 7,660 us | 16,093 us | 41,609 us |
| W16 insert | strict | B | 122 us | 393 us | 561 us | 4,693 us | 12,757 us | 38,700 us |
| W16 update | group | A | 131 us | 217 us | 250 us | 684 us | 14,109 us | 18,577 us |
| W16 update | group | B | 132 us | 218 us | 253 us | 690 us | 15,695 us | 36,480 us |
| W16 update | strict | A | 123 us | 386 us | 495 us | 11,334 us | 13,067 us | 33,343 us |
| W16 update | strict | B | 126 us | 385 us | 502 us | 11,234 us | 12,799 us | 29,050 us |
| W64 insert | group | A | 133 us | 218 us | 245 us | 587 us | 12,542 us | 13,895 us |
| W64 insert | group | B | 129 us | 228 us | 279 us | 2,431 us | 12,523 us | 36,443 us |
| W64 insert | strict | A | 123 us | 394 us | 526 us | 5,040 us | 11,886 us | 14,954 us |
| W64 insert | strict | B | 130 us | 409 us | 559 us | 7,665 us | 12,019 us | 33,423 us |
| W64 update | group | A | 136 us | 217 us | 242 us | 721 us | 11,253 us | 14,358 us |
| W64 update | group | B | 131 us | 218 us | 245 us | 577 us | 11,280 us | 22,163 us |
| W64 update | strict | A | 128 us | 392 us | 508 us | 11,320 us | 13,259 us | 36,782 us |
| W64 update | strict | B | 123 us | 384 us | 497 us | 11,243 us | 13,146 us | 36,810 us |
| W256 insert | group | A | 129 us | 250 us | 266 us | 602 us | 10,773 us | 25,656 us |
| W256 insert | group | B | 131 us | 245 us | 265 us | 579 us | 10,816 us | 14,757 us |
| W256 insert | strict | A | 127 us | 387 us | 512 us | 11,162 us | 16,049 us | 37,329 us |
| W256 insert | strict | B | 126 us | 379 us | 494 us | 10,996 us | 12,511 us | 14,961 us |
| W256 update | group | A | 130 us | 224 us | 273 us | 575 us | 11,468 us | 21,741 us |
| W256 update | group | B | 131 us | 218 us | 245 us | 595 us | 11,593 us | 22,665 us |
| W256 update | strict | A | 123 us | 379 us | 487 us | 10,876 us | 13,354 us | 32,679 us |
| W256 update | strict | B | 129 us | 380 us | 507 us | 11,017 us | 13,131 us | 17,468 us |
| SP insert | group | A | 149 us | 260 us | 272 us | 766 us | 4,660 us | 7,072 us |
| SP insert | group | B | 147 us | 233 us | 271 us | 588 us | 11,000 us | 14,328 us |
| SP insert | strict | A | 143 us | 386 us | 496 us | 11,120 us | 11,913 us | 15,240 us |
| SP insert | strict | B | 143 us | 382 us | 501 us | 7,228 us | 12,615 us | 50,058 us |
| SP update | group | A | 130 us | 258 us | 263 us | 372 us | 644 us | 8,284 us |
| SP update | group | B | 131 us | 217 us | 250 us | 568 us | 11,252 us | 16,305 us |
| SP update | strict | A | 124 us | 375 us | 464 us | 4,425 us | 14,111 us | 36,984 us |
| SP update | strict | B | 125 us | 380 us | 488 us | 11,202 us | 12,062 us | 40,990 us |
| SP update_spilled | group | A | 144 us | 262 us | 270 us | 406 us | 602 us | 8,018 us |
| SP update_spilled | group | B | 144 us | 264 us | 282 us | 593 us | 4,872 us | 12,932 us |
| SP update_spilled | strict | A | 142 us | 434 us | 524 us | 3,459 us | 11,358 us | 14,572 us |
| SP update_spilled | strict | B | 143 us | 381 us | 479 us | 11,099 us | 13,926 us | 17,978 us |

`B` / `A` a pass, paired (each pass runs the two arms back to back; the order alternates by pass):

| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|---|
| S5_1 | group | 1.183, 1.016, 1.181, 1.097, 1.041 (median 1.097) | 0.865, 1.007, 0.855, 0.954, 1.010 (median 0.954) | 1.009, 1.008, 0.997, 1.007, 1.011 (median 1.008) | 0.723, 0.719, 0.715, 0.727, 0.726 (median 0.723) | 0.855, 1.001, 0.811, 0.667, 0.961 (median 0.855) |
| S5_1 | strict | 1.019, 0.998, 1.033, 1.021, 1.026 (median 1.021) | 1.043, 0.985, 0.978, 0.985, 1.014 (median 0.985) | 1.009, 1.016, 1.009, 1.019, 1.012 (median 1.012) | 0.731, 0.728, 0.726, 0.726, 0.730 (median 0.728) | 0.958, 0.992, 0.936, 0.946, 0.955 (median 0.955) |
| S5_4 | group | 1.029, 1.303, 1.241, 1.191, 1.157 (median 1.191) | 1.023, 0.987, 0.972, 0.916, 0.932 (median 0.972) | 1.003, 0.994, 0.997, 1.000, 1.006 (median 1.000) | 0.732, 0.726, 0.740, 0.734, 0.743 (median 0.734) | 0.960, 0.681, 0.749, 0.775, 0.825 (median 0.775) |
| S5_4 | strict | 1.015, 1.111, 1.084, 1.186, 0.811 (median 1.084) | 1.024, 0.854, 0.973, 0.805, 1.158 (median 0.973) | 1.006, 1.004, 0.994, 0.998, 1.031 (median 1.004) | 0.737, 0.750, 0.739, 0.732, 0.763 (median 0.739) | 0.989, 0.828, 0.841, 0.790, 1.322 (median 0.841) |
| W16 insert | group | 1.106, 1.026, 1.009 (median 1.026) | 0.859, 0.900, 0.885 (median 0.885) | 0.759, 1.000, 1.000 (median 1.000) | 0.809, 0.789, 0.786 (median 0.789) | 0.657, 0.995, 0.925 (median 0.925) |
| W16 insert | strict | 1.122, 1.025, 1.494 (median 1.122) | 0.981, 0.997, 0.793 (median 0.981) | 1.000, 1.136, 0.880 (median 1.000) | 0.785, 0.786, 0.785 (median 0.785) | 0.890, 0.973, 0.664 (median 0.890) |
| W16 update | group | 0.993, 1.182, 0.892 (median 0.993) | 1.113, 0.410, 1.003 (median 1.003) | 1.032, 0.839, 1.100 (median 1.032) | 0.783, 0.795, 0.795 (median 0.795) | 1.009, 0.697, 1.103 (median 1.009) |
| W16 update | strict | 1.316, 0.988, 1.127 (median 1.127) | 0.799, 0.998, 1.035 (median 0.998) | 0.962, 1.000, 1.000 (median 1.000) | 0.793, 0.798, 0.793 (median 0.793) | 0.755, 1.012, 0.884 (median 0.884) |
| W64 insert | group | 1.180, 0.780, 0.818 (median 0.818) | 0.992, 1.024, 0.872 (median 0.992) | 0.964, 1.111, 0.852 (median 0.964) | 0.714, 0.715, 0.716 (median 0.715) | 0.888, 1.211, 0.899 (median 0.899) |
| W64 insert | strict | 0.998, 0.975, 1.000 (median 0.998) | 0.999, 1.011, 0.985 (median 0.999) | 1.091, 1.043, 0.957 (median 1.043) | 0.716, 0.716, 0.715 (median 0.716) | 1.002, 1.027, 1.000 (median 1.002) |
| W64 update | group | 0.919, 1.050, 0.987 (median 0.987) | 1.037, 0.888, 1.002 (median 1.002) | 1.000, 1.036, 0.966 (median 1.000) | 0.605, 0.640, 0.630 (median 0.630) | 1.085, 0.944, 0.980 (median 0.980) |
| W64 update | strict | 0.996, 0.997, 1.250 (median 0.997) | 0.991, 0.990, 0.612 (median 0.990) | 0.923, 0.962, 1.000 (median 0.962) | 0.630, 0.630, 0.630 (median 0.630) | 1.005, 1.006, 0.791 (median 1.005) |
| W256 insert | group | 1.175, 0.885, 0.721 (median 0.885) | 1.049, 0.956, 21.666 (median 1.049) | 1.227, 0.793, 1.188 (median 1.188) | 0.598, 0.598, 0.601 (median 0.598) | 1.284, 0.845, 1.925 (median 1.284) |
| W256 insert | strict | 1.051, 0.937, 2.351 (median 1.051) | 0.976, 1.007, 0.089 (median 0.976) | 0.960, 0.966, 0.792 (median 0.960) | 0.631, 0.599, 0.555 (median 0.599) | 0.949, 1.067, 0.410 (median 0.949) |
| W256 update | group | 0.927, 2.195, 0.457 (median 0.927) | 1.097, 0.868, 20.205 (median 1.097) | 0.833, 0.698, 1.667 (median 0.833) | 0.326, 0.334, 0.313 (median 0.326) | 0.859, 0.448, 4.225 (median 0.859) |
| W256 update | strict | 1.093, 1.533, 1.433 (median 1.433) | 0.983, 0.950, 0.256 (median 0.950) | 1.042, 0.867, 1.100 (median 1.042) | 0.349, 0.348, 0.305 (median 0.348) | 0.912, 0.647, 0.677 (median 0.677) |
| SP insert | group | 2.084, 1.024, 0.574 (median 1.024) | 0.137, 0.997, 15.493 (median 0.997) | 0.900, 1.125, 1.625 (median 1.125) | 0.867, 0.868, 0.866 (median 0.867) | 0.434, 1.008, 2.722 (median 1.008) |
| SP insert | strict | 0.417, 1.068, 0.970 (median 0.970) | 1.105, 1.002, 1.059 (median 1.059) | 1.000, 0.923, 1.083 (median 1.000) | 0.867, 0.868, 0.867 (median 0.867) | 2.519, 0.934, 1.031 (median 1.031) |
| SP update | group | 0.989, 0.948, 0.455 (median 0.948) | 1.011, 1.048, 17.472 (median 1.048) | 1.000, 0.941, 1.667 (median 1.000) | 0.714, 0.714, 0.714 (median 0.714) | 1.026, 1.047, 4.037 (median 1.047) |
| SP update | strict | 0.536, 1.013, 1.124 (median 1.013) | 0.775, 1.018, 0.701 (median 0.775) | 0.833, 1.077, 1.077 (median 1.077) | 0.761, 0.727, 0.724 (median 0.727) | 1.946, 0.985, 0.888 (median 0.985) |
| SP update_spilled | group | 0.914, 0.896, 0.450 (median 0.896) | 1.271, 0.352, 22.634 (median 1.271) | 1.000, 1.118, 1.778 (median 1.118) | 0.881, 0.886, 0.881 (median 0.881) | 1.007, 1.051, 4.323 (median 1.051) |
| SP update_spilled | strict | 0.987, 1.005, 0.909 (median 0.987) | 1.163, 1.000, 1.226 (median 1.163) | 1.091, 0.938, 0.929 (median 0.938) | 0.902, 0.887, 0.890 (median 0.890) | 1.012, 0.992, 1.100 (median 1.012) |

`commit.wal_flush` over the passes summed: waits, total time, the quantiles (us, the log2 bucket's upper
bound), and the rolls and roll-blocked waits (count, us) a pass:

| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |
|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 168,844 | 443.5 s | 2,627 us | 256 us | 16,384 us | 16,384 us | 4, 5, 4, 5, 4 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | group | B | 183,038 | 412.3 s | 2,253 us | 256 us | 16,384 us | 16,384 us | 3, 4, 4, 4, 3 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | A | 141,099 | 59.8 s | 424 us | 128 us | 512 us | 16,384 us | 4, 4, 4, 4, 4 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_1 | strict | B | 143,993 | 58.4 s | 406 us | 128 us | 512 us | 16,384 us | 3, 3, 3, 3, 3 | 0 (0), 0 (0), 0 (0), 0 (0), 0 (0) |
| S5_4 | group | A | 223,257 | 597.7 s | 2,677 us | 256 us | 16,384 us | 16,384 us | 6, 6, 5, 7, 5 | 17 (36,249), 18 (11,131), 13 (38,603), 21 (85,538), 14 (51,039) |
| S5_4 | group | B | 265,593 | 562.7 s | 2,119 us | 256 us | 16,384 us | 16,384 us | 5, 6, 5, 6, 5 | 15 (15,225), 16 (41,738), 13 (87,521), 15 (68,114), 14 (89,541) |
| S5_4 | strict | A | 187,767 | 355.4 s | 1,893 us | 256 us | 16,384 us | 16,384 us | 6, 5, 5, 5, 5 | 16 (36,263), 12 (47,766), 11 (5,849), 12 (123,143), 14 (16,647) |
| S5_4 | strict | B | 195,310 | 344.3 s | 1,763 us | 256 us | 16,384 us | 16,384 us | 4, 5, 4, 4, 3 | 9 (7,534), 12 (40,673), 8 (32,250), 9 (30,505), 7 (30,711) |
| W16 insert | group | A | 60,000 | 48.1 s | 802 us | 256 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 insert | group | B | 60,000 | 41.3 s | 689 us | 256 us | 2,048 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 insert | strict | A | 60,000 | 23.1 s | 385 us | 128 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 insert | strict | B | 60,000 | 19.0 s | 317 us | 128 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 update | group | A | 60,000 | 46.5 s | 775 us | 256 us | 2,048 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 update | group | B | 60,000 | 43.4 s | 723 us | 256 us | 4,096 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 update | strict | A | 60,000 | 21.8 s | 363 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W16 update | strict | B | 60,000 | 19.0 s | 317 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 insert | group | A | 60,000 | 36.3 s | 605 us | 256 us | 2,048 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 insert | group | B | 60,000 | 36.1 s | 602 us | 256 us | 4,096 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 insert | strict | A | 60,000 | 18.6 s | 310 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 insert | strict | B | 60,000 | 18.8 s | 313 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 update | group | A | 60,000 | 34.9 s | 581 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 update | group | B | 60,000 | 34.9 s | 581 us | 256 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 update | strict | A | 60,000 | 18.5 s | 309 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W64 update | strict | B | 60,000 | 17.3 s | 288 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 insert | group | A | 60,000 | 22.9 s | 382 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 insert | group | B | 60,000 | 26.1 s | 435 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 insert | strict | A | 60,000 | 22.9 s | 382 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 insert | strict | B | 60,000 | 19.5 s | 325 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 update | group | A | 60,000 | 41.5 s | 691 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 update | group | B | 60,000 | 33.9 s | 565 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 update | strict | A | 60,000 | 21.2 s | 354 us | 128 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| W256 update | strict | B | 60,000 | 15.6 s | 260 us | 128 us | 256 us | 4,096 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP insert | group | A | 30,000 | 12.2 s | 405 us | 256 us | 1,024 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP insert | group | B | 30,000 | 12.8 s | 425 us | 256 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP insert | strict | A | 30,000 | 8.4 s | 280 us | 128 us | 256 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP insert | strict | B | 30,000 | 10.2 s | 340 us | 128 us | 512 us | 8,192 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update | group | A | 30,000 | 10.9 s | 365 us | 256 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update | group | B | 30,000 | 15.6 s | 521 us | 256 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update | strict | A | 30,000 | 8.5 s | 284 us | 128 us | 1,024 us | 4,096 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update | strict | B | 30,000 | 9.3 s | 311 us | 128 us | 512 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update_spilled | group | A | 30,000 | 10.4 s | 345 us | 256 us | 256 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update_spilled | group | B | 30,000 | 15.1 s | 503 us | 256 us | 4,096 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update_spilled | strict | A | 30,000 | 8.6 s | 286 us | 128 us | 512 us | 4,096 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |
| SP update_spilled | strict | B | 30,000 | 8.9 s | 297 us | 128 us | 256 us | 16,384 us | 0, 0, 0 | 0 (0), 0 (0), 0 (0) |

Arm B's row records and undo appends, the passes summed (`wal_packed_row_*`, `wal_row_*`):

| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log | a packed record |
|---|---|---|---|---|---|---|---|---|
| S5_1 | group | 194,653 | 1,095,038,264 B | 7,566,453 | 611,264,488 B | 0 (0 B) | 55.8 % | 80.8 B |
| S5_1 | strict | 156,499 | 892,218,656 B | 6,089,267 | 492,652,008 B | 0 (0 B) | 55.2 % | 80.9 B |
| S5_4 | group | 278,586 | 1,654,933,416 B | 10,857,903 | 886,392,448 B | 0 (0 B) | 53.6 % | 81.6 B |
| S5_4 | strict | 212,137 | 1,267,811,864 B | 8,260,033 | 672,492,672 B | 0 (0 B) | 53.0 % | 81.4 B |
| W16 insert | group | 60,000 | 16,469,080 B | 134,173 | 8,358,776 B | 0 (0 B) | 50.8 % | 62.3 B |
| W16 insert | strict | 60,000 | 16,534,048 B | 134,178 | 8,358,016 B | 0 (0 B) | 50.6 % | 62.3 B |
| W16 update | group | 60,000 | 14,826,176 B | 120,000 | 9,119,728 B | 0 (0 B) | 61.5 % | 76.0 B |
| W16 update | strict | 60,000 | 15,118,192 B | 120,000 | 9,119,736 B | 0 (0 B) | 60.3 % | 76.0 B |
| W64 insert | group | 60,000 | 18,151,824 B | 133,553 | 8,395,960 B | 0 (0 B) | 46.3 % | 62.9 B |
| W64 insert | strict | 60,000 | 18,231,016 B | 133,550 | 8,395,832 B | 0 (0 B) | 46.1 % | 62.9 B |
| W64 update | group | 60,000 | 14,931,104 B | 120,000 | 9,525,504 B | 0 (0 B) | 63.8 % | 79.4 B |
| W64 update | strict | 60,000 | 15,670,392 B | 120,000 | 9,525,072 B | 0 (0 B) | 60.8 % | 79.4 B |
| W256 insert | group | 60,000 | 26,424,040 B | 130,977 | 8,280,680 B | 0 (0 B) | 31.3 % | 63.2 B |
| W256 insert | strict | 60,000 | 25,822,880 B | 131,168 | 8,291,176 B | 0 (0 B) | 32.1 % | 63.2 B |
| W256 update | group | 60,000 | 15,230,520 B | 120,000 | 10,071,704 B | 0 (0 B) | 66.1 % | 83.9 B |
| W256 update | strict | 60,000 | 16,190,888 B | 120,000 | 10,071,560 B | 0 (0 B) | 62.2 % | 83.9 B |
| SP insert | group | 30,000 | 22,377,472 B | 97,097 | 5,408,736 B | 0 (0 B) | 24.2 % | 55.7 B |
| SP insert | strict | 30,000 | 22,381,144 B | 97,094 | 5,408,520 B | 0 (0 B) | 24.2 % | 55.7 B |
| SP update | group | 30,000 | 6,010,064 B | 60,000 | 4,072,592 B | 0 (0 B) | 67.8 % | 67.9 B |
| SP update | strict | 30,000 | 6,487,696 B | 60,000 | 4,072,496 B | 0 (0 B) | 62.8 % | 67.9 B |
| SP update_spilled | group | 30,000 | 21,799,208 B | 90,000 | 5,982,464 B | 0 (0 B) | 27.4 % | 66.5 B |
| SP update_spilled | strict | 30,000 | 22,134,216 B | 90,000 | 5,982,424 B | 0 (0 B) | 27.0 % | 66.5 B |

The log by class, bytes a row, the passes pooled (arm A has no row tally: its row records are its
untallied remainder less arm B's, which is every record that is neither a row's, a split nor an image):

| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|---|
| S5_1 | group | A | 7,793 B | 5,245 B (read) | 1,213 B | 885 B | 450 B (taken as B's) |
| S5_1 | group | B | 5,626 B | 3,140 B | 1,214 B | 821 B | 450 B |
| S5_1 | strict | A | 7,831 B | 5,246 B (read) | 1,214 B | 920 B | 450 B (taken as B's) |
| S5_1 | strict | B | 5,701 B | 3,148 B | 1,209 B | 894 B | 450 B |
| S5_4 | group | A | 8,086 B | 5,254 B (read) | 1,215 B | 1,167 B | 451 B (taken as B's) |
| S5_4 | group | B | 5,940 B | 3,182 B | 1,231 B | 1,077 B | 451 B |
| S5_4 | strict | A | 8,038 B | 5,241 B (read) | 1,204 B | 1,141 B | 452 B (taken as B's) |
| S5_4 | strict | B | 5,976 B | 3,170 B | 1,210 B | 1,145 B | 452 B |
| W16 insert | group | A | 346 B | 215 B (read) | 66 B | 0 B | 64 B (taken as B's) |
| W16 insert | group | B | 274 B | 139 B | 71 B | 0 B | 64 B |
| W16 insert | strict | A | 351 B | 215 B (read) | 70 B | 2 B | 64 B (taken as B's) |
| W16 insert | strict | B | 276 B | 139 B | 70 B | 1 B | 64 B |
| W16 update | group | A | 312 B | 216 B (read) | 0 B | 32 B | 65 B (taken as B's) |
| W16 update | group | B | 247 B | 152 B | 0 B | 30 B | 65 B |
| W16 update | strict | A | 317 B | 216 B (read) | 0 B | 36 B | 65 B (taken as B's) |
| W16 update | strict | B | 252 B | 152 B | 0 B | 35 B | 65 B |
| W64 insert | group | A | 423 B | 261 B (read) | 98 B | 0 B | 64 B (taken as B's) |
| W64 insert | group | B | 303 B | 140 B | 98 B | 0 B | 64 B |
| W64 insert | strict | A | 425 B | 261 B (read) | 98 B | 1 B | 65 B (taken as B's) |
| W64 insert | strict | B | 304 B | 140 B | 98 B | 1 B | 65 B |
| W64 update | group | A | 398 B | 312 B (read) | 0 B | 21 B | 65 B (taken as B's) |
| W64 update | group | B | 249 B | 159 B | 0 B | 25 B | 65 B |
| W64 update | strict | A | 414 B | 312 B (read) | 0 B | 37 B | 65 B (taken as B's) |
| W64 update | strict | B | 261 B | 159 B | 0 B | 37 B | 65 B |
| W256 insert | group | A | 735 B | 433 B (read) | 237 B | 0 B | 64 B (taken as B's) |
| W256 insert | group | B | 440 B | 138 B | 238 B | 0 B | 64 B |
| W256 insert | strict | A | 724 B | 435 B (read) | 223 B | 1 B | 65 B (taken as B's) |
| W256 insert | strict | B | 430 B | 138 B | 227 B | 1 B | 65 B |
| W256 update | group | A | 782 B | 696 B (read) | 0 B | 19 B | 67 B (taken as B's) |
| W256 update | group | B | 254 B | 168 B | 0 B | 19 B | 67 B |
| W256 update | strict | A | 808 B | 696 B (read) | 0 B | 45 B | 67 B (taken as B's) |
| W256 update | strict | B | 270 B | 168 B | 0 B | 35 B | 67 B |
| SP insert | group | A | 860 B | 295 B (read) | 49 B | 211 B | 306 B (taken as B's) |
| SP insert | group | B | 746 B | 180 B | 49 B | 211 B | 306 B |
| SP insert | strict | A | 860 B | 295 B (read) | 49 B | 211 B | 306 B (taken as B's) |
| SP insert | strict | B | 746 B | 180 B | 49 B | 211 B | 306 B |
| SP update | group | A | 281 B | 216 B (read) | 0 B | 0 B | 65 B (taken as B's) |
| SP update | group | B | 200 B | 136 B | 0 B | 0 B | 65 B |
| SP update | strict | A | 294 B | 216 B (read) | 0 B | 13 B | 65 B (taken as B's) |
| SP update | strict | B | 216 B | 136 B | 0 B | 15 B | 65 B |
| SP update_spilled | group | A | 823 B | 296 B (read) | 0 B | 221 B | 306 B (taken as B's) |
| SP update_spilled | group | B | 727 B | 199 B | 0 B | 221 B | 306 B |
| SP update_spilled | strict | A | 826 B | 296 B (read) | 0 B | 224 B | 307 B (taken as B's) |
| SP update_spilled | strict | B | 738 B | 199 B | 0 B | 232 B | 307 B |

The host's 1-min load at each run's start, by pass (`builders`, the compilers and `ctest`s running, in
parentheses where not 0):

| cell | dur | arm | load a pass |
|---|---|---|---|
| S5_1 | group | A | 2.21, 2.04, 1.23, 1.98, 2.45 |
| S5_1 | group | B | 2.16, 1.42, 1.54, 1.29, 2.62 |
| S5_1 | strict | A | 2.17, 1.80, 1.86, 1.96, 2.66 |
| S5_1 | strict | B | 1.96, 1.89, 2.06, 2.14, 2.25 |
| S5_4 | group | A | 1.89, 2.35, 1.75, 2.27, 2.36 |
| S5_4 | group | B | 2.85, 1.85, 2.25, 1.90, 3.07 |
| S5_4 | strict | A | 3.03, 2.31, 2.58, 2.17, 3.31 |
| S5_4 | strict | B | 2.97, 2.60, 2.18, 2.50, 3.01 |
| W16 | group | A | 2.73, 2.87, 2.44 |
| W16 | group | B | 2.46, 3.04, 2.22 |
| W16 | strict | A | 2.32, 2.36, 2.03 |
| W16 | strict | B | 2.02, 2.75, 1.80 |
| W64 | group | A | 1.87, 2.04, 1.62 |
| W64 | group | B | 1.80, 2.13, 1.53 |
| W64 | strict | A | 1.68, 2.13, 1.48 |
| W64 | strict | B | 1.53, 1.95, 1.38 |
| W256 | group | A | 1.52, 1.74, 1.32 |
| W256 | group | B | 1.51, 1.88, 1.29 |
| W256 | strict | A | 1.47, 1.52, 1.27 |
| W256 | strict | B | 1.37, 1.63, 1.31 |
| SP | group | A | 1.35, 1.31, 1.36 |
| SP | group | B | 1.35, 1.37, 1.33 |
| SP | strict | A | 1.40, 1.29, 1.31 |
| SP | strict | B | 1.37, 1.29, 1.26 |

Waits (ASH, 10 Hz, the unit's measured window), each unit's last pass: samples, the shares by class, the
five largest events, and the samples by core where there is more than one:
- S5_1 group A (pass 5 of 5): 1323 samples; by class Commit 70 %, CPU 18 %, Application 10 %, System I/O 2 %; commit.wal_flush (Commit) 928, cpu.on_cpu (CPU) 239, app.lock_wait (Application) 133, sysio.wal_write (System I/O) 21, sysio.checkpoint (System I/O) 2
- S5_1 group B (pass 5 of 5): 1320 samples; by class Commit 70 %, CPU 19 %, Application 9 %, System I/O 1 %; commit.wal_flush (Commit) 929, cpu.on_cpu (CPU) 254, app.lock_wait (Application) 125, sysio.wal_write (System I/O) 11, sysio.checkpoint (System I/O) 1
- S5_1 strict A (pass 5 of 5): 1086 samples; by class CPU 62 %, Application 36 %, System I/O 1 %; cpu.on_cpu (CPU) 678, app.lock_wait (Application) 396, sysio.checkpoint (System I/O) 9, sysio.wal_write (System I/O) 3
- S5_1 strict B (pass 5 of 5): 1119 samples; by class CPU 65 %, Application 34 %, System I/O 1 %; cpu.on_cpu (CPU) 722, app.lock_wait (Application) 386, sysio.checkpoint (System I/O) 9, sysio.wal_write (System I/O) 2
- S5_4 group A (pass 5 of 5): 1435 samples; by class Commit 88 %, CPU 6 %, Application 3 %, System I/O 3 %; commit.wal_flush (Commit) 1259, cpu.on_cpu (CPU) 87, app.lock_wait (Application) 49, sysio.wal_write (System I/O) 35, sysio.checkpoint (System I/O) 5
  - by core: core 0: 427 (commit.wal_flush 349, cpu.on_cpu 39, sysio.wal_write 23); core 1: 347 (commit.wal_flush 310, app.lock_wait 17, cpu.on_cpu 14); core 2: 309 (commit.wal_flush 281, cpu.on_cpu 15, app.lock_wait 10); core 3: 352 (commit.wal_flush 319, cpu.on_cpu 19, app.lock_wait 10)
- S5_4 group B (pass 5 of 5): 1389 samples; by class Commit 86 %, CPU 6 %, Application 6 %, System I/O 2 %; commit.wal_flush (Commit) 1193, cpu.on_cpu (CPU) 88, app.lock_wait (Application) 87, sysio.wal_write (System I/O) 18, sysio.checkpoint (System I/O) 3
  - by core: core 0: 357 (commit.wal_flush 288, cpu.on_cpu 44, app.lock_wait 22); core 1: 332 (commit.wal_flush 279, app.lock_wait 24, cpu.on_cpu 19); core 2: 356 (commit.wal_flush 322, app.lock_wait 19, cpu.on_cpu 11); core 3: 344 (commit.wal_flush 304, app.lock_wait 22, cpu.on_cpu 14)
- S5_4 strict A (pass 5 of 5): 1475 samples; by class Commit 60 %, Application 33 %, CPU 5 %, System I/O 2 %; commit.wal_flush (Commit) 748, app.lock_wait (Application) 494, commit.ceiling_wait (Commit) 131, cpu.on_cpu (CPU) 76, sysio.wal_write (System I/O) 20
  - by core: core 0: 363 (commit.wal_flush 191, app.lock_wait 107, commit.ceiling_wait 37); core 1: 360 (commit.wal_flush 172, app.lock_wait 125, commit.ceiling_wait 42); core 2: 389 (commit.wal_flush 199, app.lock_wait 133, commit.ceiling_wait 24); core 3: 363 (commit.wal_flush 186, app.lock_wait 129, commit.ceiling_wait 28)
- S5_4 strict B (pass 5 of 5): 1463 samples; by class Commit 59 %, Application 33 %, CPU 6 %, System I/O 2 %; commit.wal_flush (Commit) 752, app.lock_wait (Application) 487, commit.ceiling_wait (Commit) 115, cpu.on_cpu (CPU) 85, sysio.wal_write (System I/O) 21
  - by core: core 0: 372 (commit.wal_flush 180, app.lock_wait 114, commit.ceiling_wait 40); core 1: 352 (commit.wal_flush 202, app.lock_wait 114, cpu.on_cpu 18); core 2: 373 (commit.wal_flush 170, app.lock_wait 126, commit.ceiling_wait 43); core 3: 366 (commit.wal_flush 200, app.lock_wait 133, commit.ceiling_wait 17)
- W16 insert group A (pass 3 of 3): 164 samples; by class Commit 95 %, CPU 5 %; commit.wal_flush (Commit) 155, cpu.on_cpu (CPU) 9
- W16 insert group B (pass 3 of 3): 165 samples; by class Commit 88 %, CPU 12 %; commit.wal_flush (Commit) 145, cpu.on_cpu (CPU) 20
- W16 insert strict A (pass 3 of 3): 244 samples; by class CPU 100 %; cpu.on_cpu (CPU) 244
- W16 insert strict B (pass 3 of 3): 165 samples; by class CPU 100 %; cpu.on_cpu (CPU) 165
- W16 update group A (pass 3 of 3): 153 samples; by class Commit 97 %, CPU 3 %, System I/O 1 %; commit.wal_flush (Commit) 148, cpu.on_cpu (CPU) 4, sysio.wal_write (System I/O) 1
- W16 update group B (pass 3 of 3): 178 samples; by class Commit 99 %, CPU 1 %; commit.wal_flush (Commit) 176, cpu.on_cpu (CPU) 2
- W16 update strict A (pass 3 of 3): 219 samples; by class CPU 100 %; cpu.on_cpu (CPU) 219
- W16 update strict B (pass 3 of 3): 197 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 196, sysio.checkpoint (System I/O) 1
- W64 insert group A (pass 3 of 3): 120 samples; by class Commit 94 %, CPU 6 %; commit.wal_flush (Commit) 113, cpu.on_cpu (CPU) 7
- W64 insert group B (pass 3 of 3): 140 samples; by class Commit 71 %, CPU 29 %; commit.wal_flush (Commit) 99, cpu.on_cpu (CPU) 41
- W64 insert strict A (pass 3 of 3): 166 samples; by class CPU 100 %; cpu.on_cpu (CPU) 166
- W64 insert strict B (pass 3 of 3): 167 samples; by class CPU 100 %; cpu.on_cpu (CPU) 167
- W64 update group A (pass 3 of 3): 126 samples; by class Commit 98 %, System I/O 1 %, CPU 1 %; commit.wal_flush (Commit) 124, sysio.wal_write (System I/O) 1, cpu.on_cpu (CPU) 1
- W64 update group B (pass 3 of 3): 115 samples; by class Commit 95 %, CPU 4 %, System I/O 1 %; commit.wal_flush (Commit) 109, cpu.on_cpu (CPU) 5, sysio.wal_write (System I/O) 1
- W64 update strict A (pass 3 of 3): 176 samples; by class CPU 100 %; cpu.on_cpu (CPU) 176
- W64 update strict B (pass 3 of 3): 141 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 140, sysio.checkpoint (System I/O) 1
- W256 insert group A (pass 3 of 3): 56 samples; by class CPU 52 %, Commit 48 %; cpu.on_cpu (CPU) 29, commit.wal_flush (Commit) 27
- W256 insert group B (pass 3 of 3): 73 samples; by class Commit 67 %, CPU 33 %; commit.wal_flush (Commit) 49, cpu.on_cpu (CPU) 24
- W256 insert strict A (pass 3 of 3): 172 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 170, sysio.checkpoint (System I/O) 2
- W256 insert strict B (pass 3 of 3): 66 samples; by class CPU 100 %; cpu.on_cpu (CPU) 66
- W256 update group A (pass 3 of 3): 57 samples; by class CPU 54 %, Commit 46 %; cpu.on_cpu (CPU) 31, commit.wal_flush (Commit) 26
- W256 update group B (pass 3 of 3): 125 samples; by class Commit 97 %, CPU 2 %, System I/O 1 %; commit.wal_flush (Commit) 121, cpu.on_cpu (CPU) 3, sysio.wal_write (System I/O) 1
- W256 update strict A (pass 3 of 3): 107 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 106, sysio.checkpoint (System I/O) 1
- W256 update strict B (pass 3 of 3): 77 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 76, sysio.checkpoint (System I/O) 1
- SP insert group A (pass 3 of 3): 26 samples; by class Commit 62 %, CPU 38 %; commit.wal_flush (Commit) 16, cpu.on_cpu (CPU) 10
- SP insert group B (pass 3 of 3): 48 samples; by class Commit 60 %, CPU 40 %; commit.wal_flush (Commit) 29, cpu.on_cpu (CPU) 19
- SP insert strict A (pass 3 of 3): 83 samples; by class CPU 100 %; cpu.on_cpu (CPU) 83
- SP insert strict B (pass 3 of 3): 80 samples; by class CPU 100 %; cpu.on_cpu (CPU) 80
- SP update group A (pass 3 of 3): 30 samples; by class CPU 60 %, Commit 40 %; cpu.on_cpu (CPU) 18, commit.wal_flush (Commit) 12
- SP update group B (pass 3 of 3): 58 samples; by class Commit 98 %, CPU 2 %; commit.wal_flush (Commit) 57, cpu.on_cpu (CPU) 1
- SP update strict A (pass 3 of 3): 97 samples; by class CPU 100 %; cpu.on_cpu (CPU) 97
- SP update strict B (pass 3 of 3): 87 samples; by class CPU 100 %; cpu.on_cpu (CPU) 87
- SP update_spilled group A (pass 3 of 3): 26 samples; by class Commit 54 %, CPU 46 %; commit.wal_flush (Commit) 14, cpu.on_cpu (CPU) 12
- SP update_spilled group B (pass 3 of 3): 61 samples; by class Commit 92 %, CPU 8 %; commit.wal_flush (Commit) 56, cpu.on_cpu (CPU) 5
- SP update_spilled strict A (pass 3 of 3): 89 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 88, sysio.checkpoint (System I/O) 1
- SP update_spilled strict B (pass 3 of 3): 83 samples; by class CPU 99 %, System I/O 1 %; cpu.on_cpu (CPU) 82, sysio.checkpoint (System I/O) 1
