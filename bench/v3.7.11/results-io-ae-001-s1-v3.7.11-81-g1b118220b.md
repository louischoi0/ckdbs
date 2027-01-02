# IO-AE-001-S1 - what a read sent ahead of a write is worth, measured with a `SELECT` and no build

[measured] **The ceiling is there in throughput, and it is a set of keys that shows it.** A writer of cold batches of 8 keys, asked ahead, wrote **at least 1.45 times** its base's
batches at `cores = 4` (four pairs: 1.45, 1.54, 3.17, 13.39) and at least 1.27 times at `cores = 1` (1.27, 1.35, 4.36). The larger ratios are bases that stalled.

**One key gains less than its ratios say.** At 4 cores they are 2.34, 34.18 and 2.42, more than the base's own reads could give back: the base was slowed by its
log and its checkpoint too. What stands is the slowest asked slice over the fastest base of five, **1.10**, and about 1.6 at the median asked slice. At 1 core, back to back, it gains nothing (0.83, 1.15, 0.93).

**p99 shows nothing that can be relied on.** Stalls of tens to hundreds of ms fall on every arm. B1 at 4 cores, K = 8 passes the rule in run 3 and reads 2.23 and 6.65
times the base in runs 1 and 2, and an arm whose keys were half wrong passes it too.

Order: `instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md`, S1. The verdict on Q1 is S2's; this file reads the cells.

## Stamp

| | |
|---|---|
| Worktree | `wf-io-ae-001` at `1b118220b` (`v3.7.11-81-g1b118220b`); the driver's changes uncommitted at the time, committed with this file |
| Server | `Release`, built at `918abd095` (`v3.7.11-80-g918abd095`, what it reports), whose engine source is the same; sha256 `b5863539915a9132...`. **No engine change: this is a premise, not an A/B of builds** |
| Method | **`DEV-GATED`, looser than `bench/README.md` defines it**: 90 s idle and a probe of random 8 KiB `O_DIRECT` reads once a **mount**, not a cell. Inside a mount a closed slice is followed by a `SYNC` and 3 s. CLA's proposal, adopted under auto gate (runner run 1798740680997), not the operator's |
| Device | the host's NVMe, xfs; the probe's p50 47.7 µs before run 1, 47.5 µs before run 2, 49.1 µs before run 3, 49.8 µs after it |
| Host | the ukjin workstation; server on CPU 1 (`cores = 1`) or 0 to 3, sessions on CPUs 4 to 6 and 8 to 15 |
| Durability | **`relaxed`**: no sync a batch, so the figures are a ceiling |
| Shape | btree of 900,000 rows, 1,007 MiB, pool 16,384 frames (128 MiB), in a memory-limited scope; `disk_queue` at its default |
| Window | 2027-01-01 03:40 to 04:16 (KST), under `mlock measure`; no wait for the lock |
| Budget | 23.3 of 25 minutes: runs of 12.1, 3.7 and 7.5 |
| Rule | `archive/io-ae-001-s1/rule.md`, written at 03:42 (KST), before the first slice at 03:43. Its first line was corrected after run 3, so the file's timestamp does not show it |
| Raw | `archive/io-ae-001-s1/`: `run1.log`, `run1-oom.txt`; `run2.log`, `run2-slices.jsonl`; `run3.log`, `run3.json` (every percentile, p0 and p25 included, waits, ASH); `read.py` applies the rule to a run |
| Perf archive | `db-perf-archive` at `0c0af0b` holds no such cell; what it bounds at C01 to C04 is the order's §1.3 |
| Suite | not executed; no build input changed |

**Not kept to in `bench/README.md`**: the server ran from the build tree and not from a copy (nothing rebuilt it, the sha256 stands); the host's load was recorded around run 3
only (0.22 before, 1.43 after, nothing competing), not a cell, and not for runs 1 and 2.

**Three runs, and why.**

1. Run 1, both core counts, 128 MiB of page cache over the server's own memory. The 1-core mount finished. In the 4-core mount's first round
   the kernel killed the server for the scope's limit, in TB at K = 64: 91 of its 98 MiB of page cache were dirty or being
   written back (`run1-oom.txt`). **The rig's limit, not an engine fault.** The driver wrote its JSON at the end only, so run 1 is its log lines.
2. Run 2, 4 cores, 256 MiB. In its first round a `SYNC` after TB at K = 8 outlasted the control session's 5 s timeout; the server then stopped
   cleanly. It keeps 24 of the round's 26 slices, 23 of them in its log.
3. Run 3, 4 cores, 256 MiB, three whole rounds, **without the closed pair at K = 64**.

**Cut or lost.** The closed pair at 4 cores, K = 64 (run 2 has one TB slice, 471 batches a second, and no base). **ASH and the wait table for the
1-core cells**: a repeat for them did not fit. The two core counts ran under different page cache, so no figure is read across them.

## 1. Four cores (run 3)

Each cell lists rounds 1 / 2 / 3. The ratio is p99 over A's for an open arm, batches a second over TA's for a closed one. A: nothing asked.
B`g`: the batch's keys asked `g` device reads ahead, shared over 8 connections (one at K = 1). O10: by one `SELECT`. C10: half the keys wrong. TA, TB: batches back to back, without and with the ask.
"Point" is two sessions reading resident rows on the writer's core. **`!`** marks a slice with batches due and never sent, whose p99 reads low; such a p99 passes nothing (rule 3).

| cores | K | arm | batches | writer p50 | writer p99 | point p50 | point p99 | reads on a core | ratio by round | passes the rule |
|---|---|---|---|---|---|---|---|---|---|---|
| 4 | 1 | A | 500 / 500 / 500 a second | 301 / 364 / 350 µs | 10,651 / 7,500 / 3,895 µs | 284 / 302 / 298 µs | 10,426 / 7,635 / 3,420 µs | 1,790 / 1,761 / 1,767 reads | - | - |
| 4 | 1 | B0 | 500 / 500 / 500 a second | 249 / 349 / 307 µs | 5,114 / 768 / 4,216 µs | 272 / 320 / 258 µs | 4,383 / 760 / 3,628 µs | 1,663 / 1,272 / 1,628 reads | 0.48 0.10 1.08 | - |
| 4 | 1 | B1 | 500 / 500 / 500 a second | 280 / 259 / 285 µs | 580 / 529 / 303,577 µs | 274 / 293 / 247 µs | 560 / 560 / 320,884 µs | 1,274 / 1,195 / 1,210 reads | 0.05 0.07 77.95 | - |
| 4 | 1 | B10 | 500 / 500 / 500 a second | 239 / 337 / 234 µs | 474 / 2,955 / 3,722 µs | 132 / 324 / 220 µs | 409 / 2,513 / 3,086 µs | 369 / 324 / 302 reads | 0.04 0.39 0.96 | point p99 |
| 4 | 1 | B100 | 500 / 500 / 500 a second | 202 / 266 / 276 µs | 650 / 1,782 / 937 µs | 190 / 269 / 267 µs | 639 / 2,243 / 907 µs | 329 / 239 / 235 reads | 0.06 0.24 0.24 | p99, point p99 |
| 4 | 1 | C10 | 500 / 500 / 500 a second | 274 / 277 / 250 µs | 687 / 8,205 / 2,710 µs | 250 / 260 / 125 µs | 586 / 7,579 / 1,880 µs | 1,461 / 1,116 / 1,166 reads | 0.06 1.09 0.70 | - |
| 4 | 1 | TA | 3,342 / 158 / 4,665 a second | 125 / 101 / 86 µs | 2,749 / 20,315 / 3,754 µs | 292 / 3,420,771 / 247 µs | 330,371 / 3,631,572! / 548,921 µs | 11,822 / 564 / 16,636 reads | - | - |
| 4 | 1 | TB | 7,832 / 5,415 / 11,286 a second | 44 / 46 / 40 µs | 664 / 3,680 / 308 µs | 266 / 311 / 220 µs | 19,964! / 21,603 / 6,094 µs | 15,328 / 10,255 / 21,701 reads | 2.34 34.18 2.42 | throughput |
| 4 | 8 | A | 255 / 254 / 255 a second | 1,272 / 829 / 812 µs | 275,695 / 74,032! / 6,769 µs | 430 / 255 / 248 µs | 343,899 / 98,781! / 8,543 µs | 7,240 / 7,180 / 7,220 reads | - | - |
| 4 | 8 | B0 | 202 / 254 / 255 a second | 506 / 493 / 430 µs | 51,264! / 28,074! / 8,411 µs | 265 / 270 / 262 µs | 58,476! / 28,384! / 7,552 µs | 2,590 / 2,693 / 2,945 reads | 0.19 0.38 1.24 | - |
| 4 | 8 | B1 | 255 / 255 / 255 a second | 438 / 432 / 428 µs | 6,178 / 11,644 / 3,330 µs | 278 / 240 / 196 µs | 6,434 / 10,801 / 3,729 µs | 2,667 / 2,216 / 2,225 reads | 0.02 0.16 0.49 | p99, point p99 |
| 4 | 8 | B10 | 255 / 255 / 255 a second | 390 / 382 / 350 µs | 305,584 / 31,316 / 3,511 µs | 278 / 262 / 270 µs | 309,268 / 31,070 / 2,854 µs | 1,156 / 1,136 / 1,086 reads | 1.11 0.42 0.52 | point p99 |
| 4 | 8 | B100 | 255 / 255 / 255 a second | 346 / 347 / 347 µs | 830 / 91,465 / 132,528 µs | 264 / 280 / 187 µs | 790 / 90,691 / 135,711 µs | 1,208 / 926 / 873 reads | 0.00 1.24 19.58 | - |
| 4 | 8 | C10 | 255 / 255 / 255 a second | 540 / 602 / 614 µs | 829 / 94,250 / 79,396 µs | 232 / 107 / 274 µs | 609 / 96,370 / 80,163 µs | 5,075 / 4,596 / 4,490 reads | 0.00 1.27 11.73 | - |
| 4 | 8 | O10 | 255 / 255 / 255 a second | 28,882 / 418 / 19,760 µs | 227,689 / 74,498 / 682,115 µs | 37,057 / 288 / 10,736 µs | 416,764 / 81,518 / 1,004,049 µs | 5,958 / 3,129 / 5,219 reads | 0.83 1.01 100.77 | - |
| 4 | 8 | TA | 152 / 955 / 570 a second | 923 / 681 / 666 µs | 58,411 / 11,265 / 14,852 µs | 1,744,697 / 654 / 28,881 µs | 2,481,005! / 125,971! / 571,856! µs | 4,320 / 27,222 / 16,203 reads | - | - |
| 4 | 8 | TB | 2,029 / 1,388 / 1,806 a second | 114 / 160 / 108 µs | 5,304 / 5,459 / 4,574 µs | 2,430 / 5,307 / 6,078 µs | 320,967! / 286,550 / 371,829 µs | 10,401 / 6,976 / 8,851 reads | 13.39 1.45 3.17 | throughput |
| 4 | 64 | A | 32 / 32 / 32 a second | 5,382 / 5,216 / 4,849 µs | 41,881 / 56,204 / 84,434 µs | 362 / 245 / 226 µs | 34,365 / 54,120 / 80,943 µs | 7,240 / 7,262 / 7,228 reads | - | - |
| 4 | 64 | B0 | 32 / 32 / 31 a second | 2,409 / 2,357 / 2,325 µs | 51,992 / 12,738 / 62,661! µs | 250 / 324 / 244 µs | 74,449 / 5,411 / 44,965! µs | 2,995 / 2,613 / 2,891 reads | 1.24 0.23 0.74 | - |
| 4 | 64 | B1 | 32 / 32 / 32 a second | 2,193 / 2,362 / 1,947 µs | 20,837 / 1,057,179 / 7,926 µs | 241 / 312 / 247 µs | 12,672 / 1,066,969 / 1,662 µs | 2,689 / 3,142 / 2,646 reads | 0.50 18.81 0.09 | - |
| 4 | 64 | B10 | 32 / 32 / 32 a second | 1,679 / 2,590 / 1,783 µs | 5,673 / 201,442 / 20,701 µs | 278 / 223 / 265 µs | 1,492 / 197,468 / 15,849 µs | 2,490 / 2,337 / 2,011 reads | 0.14 3.58 0.25 | - |
| 4 | 64 | B100 | 32 / 32 / 32 a second | 1,294 / 1,210 / 1,365 µs | 3,015 / 2,047 / 465,243 µs | 310 / 337 / 365 µs | 927 / 1,130 / 733,454 µs | 1,457 / 950 / 1,352 reads | 0.07 0.04 5.51 | - |
| 4 | 64 | C10 | 32 / 32 / 29 a second | 3,288 / 4,213 / 3,538 µs | 6,038 / 35,836 / 221,987! µs | 249 / 252 / 252 µs | 2,971 / 41,428 / 72,760! µs | 4,980 / 4,798 / 4,655 reads | 0.14 0.64 2.63 | - |
| 4 | 64 | O10 | 32 / 18 / 32 a second | 4,907 / 87,107 / 4,407 µs | 44,877 / 1,948,081! / 10,531 µs | 257 / 22,614 / 219 µs | 39,450 / 2,543,739! / 2,966! µs | 7,153 / 4,046 / 7,189 reads | 1.07 34.66 0.12 | - |

## 2. One core (run 1)

| cores | K | arm | batches | writer p50 | writer p99 | point p50 | point p99 | reads on a core | ratio by round | passes the rule |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1 | A | 500 / 500 / 500 a second | 311 / 248 / 288 µs | 684 / 2,761 / 2,899 µs | 292 / 233 / 230 µs | 698 / 1,905 / 1,721 µs | 1,981 / 1,803 / 1,747 reads | - | - |
| 1 | 1 | B0 | 500 / 500 / 500 a second | 164 / 269 / 199 µs | 438 / 204,281 / 650 µs | 224 / 267 / 247 µs | 367 / 201,856 / 541 µs | 1,761 / 1,747 / 1,766 reads | 0.64 73.99 0.22 | - |
| 1 | 1 | B1 | 500 / 500 / 500 a second | 100 / 252 / 218 µs | 11,682 / 3,477 / 6,417 µs | 128 / 94 / 240 µs | 10,196 / 2,800 / 5,622 µs | 1,705 / 1,532 / 1,770 reads | 17.07 1.26 2.21 | - |
| 1 | 1 | B10 | 500 / 500 / 500 a second | 68 / 131 / 69 µs | 408 / 37,358 / 12,630 µs | 77 / 220 / 82 µs | 437 / 19,778 / 12,190 µs | 177 / 241 / 220 reads | 0.60 13.53 4.36 | - |
| 1 | 1 | B100 | 500 / 500 / 500 a second | 75 / 210 / 67 µs | 306 / 3,600 / 42,793 µs | 84 / 217 / 84 µs | 339 / 2,991 / 36,370 µs | 170 / 71 / 195 reads | 0.45 1.30 14.76 | - |
| 1 | 1 | C10 | 500 / 500 / 500 a second | 254 / 224 / 205 µs | 7,736 / 7,976 / 9,072 µs | 247 / 217 / 233 µs | 6,772 / 7,610 / 8,257 µs | 1,008 / 994 / 1,000 reads | 11.30 2.89 3.13 | - |
| 1 | 1 | TA | 5,410 / 5,350 / 7,237 a second | 107 / 96 / 83 µs | 1,258 / 1,098 / 396! µs | 104 / 214 / 214 µs | 11,708 / 132,768 / 10,647! µs | 19,164 / 18,906 / 25,691 reads | - | - |
| 1 | 1 | TB | 4,510 / 6,159 / 6,715 a second | 77 / 78 / 76 µs | 3,882! / 1,665 / 1,096 µs | 253 / 268 / 214 µs | 571,063! / 84,221 / 9,300 µs | 8,368 / 11,570 / 13,117 reads | 0.83 1.15 0.93 | - |
| 1 | 8 | A | 262 / 262 / 262 a second | 762 / 852 / 816 µs | 117,135 / 64,885 / 23,325 µs | 225 / 244 / 241 µs | 143,112 / 85,522 / 26,849 µs | 7,437 / 7,474 / 7,466 reads | - | - |
| 1 | 8 | B0 | 195 / 260 / 262 a second | 526 / 441 / 400 µs | 627,239! / 24,689! / 2,207 µs | 250 / 206 / 102 µs | 219,158! / 30,277! / 1,306 µs | 4,472 / 5,506 / 5,046 reads | 5.35 0.38 0.09 | - |
| 1 | 8 | B1 | 262 / 262 / 244 a second | 746 / 402 / 359 µs | 733,237 / 292,470 / 51,168! µs | 261 / 161 / 74 µs | 972,057 / 376,890 / 38,719! µs | 5,710 / 5,251 / 5,485 reads | 6.26 4.51 2.19 | - |
| 1 | 8 | B10 | 262 / 262 / 262 a second | 248 / 236 / 258 µs | 78,511! / 46,536 / 26,494 µs | 231 / 70 / 71 µs | 107,034! / 76,993 / 40,758 µs | 1,577 / 1,378 / 2,296 reads | 0.67 0.72 1.14 | - |
| 1 | 8 | B100 | 262 / 262 / 262 a second | 244 / 245 / 247 µs | 43,284 / 11,785 / 226,091 µs | 191 / 215 / 69 µs | 71,219 / 13,812 / 261,566 µs | 900 / 467 / 667 reads | 0.37 0.18 9.69 | - |
| 1 | 8 | C10 | 262 / 262 / 262 a second | 578 / 495 / 473 µs | 54,925 / 10,823 / 1,802 µs | 248 / 94 / 71 µs | 66,998 / 10,866 / 1,300 µs | 5,132 / 4,093 / 3,943 reads | 0.47 0.17 0.08 | p99, point p99 |
| 1 | 8 | O10 | 262 / 262 / 262 a second | 343 / 484 / 477 µs | 1,262 / 317,887 / 66,945 µs | 66 / 219 / 88 µs | 523 / 373,791 / 82,550 µs | 3,788 / 4,792 / 4,792 reads | 0.01 4.90 2.87 | - |
| 1 | 8 | TA | 890 / 933 / 449 a second | 666 / 658 / 716 µs | 12,804! / 12,060 / 24,636! µs | 832 / 764 / 63,428 µs | 403,018! / 592,209 / 894,106! µs | 25,211 / 26,418 / 13,089 reads | - | - |
| 1 | 8 | TB | 1,206 / 1,182 / 1,958 a second | 284 / 320 / 270 µs | 10,568! / 10,732 / 5,909! µs | 28,160 / 7,754 / 594 µs | 394,384! / 357,022 / 187,335! µs | 7,336 / 8,421 / 10,815 reads | 1.35 1.27 4.36 | throughput |
| 1 | 64 | A | 33 / 33 / 15 a second | 5,357 / 5,073 / 17,517 µs | 82,858! / 8,038 / 2,329,844! µs | 303 / 248 / 1,073 µs | 68,862! / 5,176 / 1,387,780! µs | 7,436 / 7,515 / 3,729 reads | - | - |
| 1 | 64 | B0 | 33 / 33 / 33 a second | 5,593 / 5,534 / 5,261 µs | 208,762 / 21,243 / 17,178 µs | 349 / 269 / 329 µs | 361,010 / 13,297 / 7,469 µs | 7,432 / 7,497 / 7,494 reads | 2.52 2.64 0.01 | - |
| 1 | 64 | B1 | 33 / 33 / 33 a second | 4,247 / 8,584 / 5,780 µs | 5,216 / 376,458 / 262,640 µs | 290 / 2,709 / 258 µs | 4,116 / 1,010,090 / 428,838 µs | 7,495 / 7,126 / 7,297 reads | 0.06 46.83 0.11 | - |
| 1 | 64 | B10 | 33 / 33 / 33 a second | 4,471 / 3,416 / 3,541 µs | 112,693 / 23,830 / 15,855 µs | 238 / 285 / 233 µs | 183,224 / 18,474 / 12,016 µs | 6,636 / 6,094 / 6,217 reads | 1.36 2.96 0.01 | - |
| 1 | 64 | B100 | 33 / 33 / 33 a second | 638 / 652 / 673 µs | 18,898 / 33,052 / 1,666 µs | 323 / 222 / 330 µs | 7,922 / 36,168 / 632 µs | 697 / 562 / 200 reads | 0.23 4.11 0.00 | - |
| 1 | 64 | C10 | 29 / 33 / 33 a second | 6,274 / 4,361 / 4,222 µs | 517,434! / 68,673 / 13,830 µs | 254 / 237 / 206 µs | 134,162! / 64,628 / 8,685 µs | 6,249 / 6,835 / 6,816 reads | 6.24 8.54 0.01 | - |
| 1 | 64 | O10 | 33 / 27 / 33 a second | 4,597 / 5,143 / 4,812 µs | 14,657 / 705,231! / 17,832 µs | 217 / 320 / 257 µs | 9,485 / 1,097,845! / 12,198 µs | 7,410 / 6,031 / 7,413 reads | 0.18 87.73 0.01 | - |
| 1 | 64 | TA | 123 / 139 / 120 a second | 4,426 / 4,888 / 4,737 µs | 90,347! / 59,956! / 74,446! µs | 821,299 / 625,020 / 1,095,811 µs | 2,317,432! / 1,813,218! / 2,112,766! µs | 27,960 / 31,576 / 27,643 reads | - | - |
| 1 | 64 | TB | 143 / 81 / 202 a second | 4,082 / 3,763 / 3,396 µs | 66,727! / 184,634! / 62,790! µs | 1,060,931 / 1,187,404 / 278,863 µs | 2,168,108! / 2,947,094! / 1,596,731! µs | 24,017 / 13,309 / 33,169 reads | 1.16 0.58 1.68 | - |

## 3. The closed cells, read closely

"Most an ask could give" is 4 s over 4 s less the base's own time in page reads: what removing every read would do if nothing else changed.

| run, round | K | TA | TB | ratio | TA's reads | most an ask could give | the ask covered | writer p25, TA to TB |
|---|---|---|---|---|---|---|---|---|
| 3, 1 | 1 | 3,342 a second | 7,832 a second | 2.34 | 1,705 ms | 1.74 | 65 % | 81 to 25 µs |
| 3, 2 | 1 | 158 a second | 5,415 a second | 34.18 | 540 ms | 1.16 | 67 % | 79 to 26 µs |
| 3, 3 | 1 | 4,665 a second | 11,286 a second | 2.42 | 2,115 ms | 2.12 | 64 % | 79 to 25 µs |
| 2, 1 | 8 | 946 a second | 1,458 a second | 1.54 | 2,667 ms | 3.00 | 98 % | 560 to 96 µs |
| 3, 1 | 8 | 152 a second | 2,029 a second | 13.39 | 3,246 ms | 5.31 | 99 % | 670 to 88 µs |
| 3, 2 | 8 | 955 a second | 1,388 a second | 1.45 | 2,815 ms | 3.38 | 99 % | 587 to 90 µs |
| 3, 3 | 8 | 570 a second | 1,806 a second | 3.17 | 2,953 ms | 3.82 | 99 % | 567 to 88 µs |

- **K = 8 is the firmer evidence.** Two of its bases did not stall (955 and 946 a second) and give 1.45 and 1.54. Its slowest asked slice, 1,388, is 1.45 times its fastest base.
- **K = 1 has no pair free of a slowed base.** All three ratios pass what the reads could give: round 1's base has a statement of 319 ms and 335 ms of log writes, round 2's a statement
  of 3.05 s, round 3's 1,000 ms of checkpoint against TB's 8. The five bases of runs 1 to 3 at 4 cores read 158 to 4,940 a second, and the slowest asked slice, 5,415, is above them all.
  In the other direction the one asker covered two batches in three, the rest already caught by the writer: this TB is below the ceiling.
- **The writer's p25 is what the stalls do not reach, and it repeats**: 54 µs less at K = 1, near the device's own 49; about a sixth at K = 8.
- **The order of the slices slowed some bases.** Round 1's TA at K = 8 follows a TB that wrote 1,771 MiB, and round 3's TA at K = 1 one that wrote 3,553; the drive takes about a minute to recover, not 3 s. TB at K = 8 came last in every round, which works against it.
- **The point readers beside the writer** pay at K = 8: their p50 is 2.0 to 6.1 ms with the ask against 0.65 and 0.69 ms where the base did not stall, and at 1 core 28.2 and 7.8 against 0.8 in rounds 1 and 2.
  The rule passes K = 8 only because it compares with the worst base. At K = 1 and 4 cores nothing is paid, 220 to 311 µs against 247 and 292.
  `[assumed]`: a faster writer takes more of its core and writes back more.

## 4. The hypotheses

- **H1 holds** for throughput (§3) and for the writer's p50 in the open arms, with 100 device reads of lead, medians of three: at 4 cores 829 to 347 µs (K = 8) and 5,216 to 1,294 µs (K = 64), at 1 core 816 to 245 µs and
  5,357 to 652 µs. At K = 1 it goes from 350 to 266 µs at 4 cores and from 288 to 75 at 1 core, where one round of three read 210. For p99 it is neither shown nor refuted.
- **H2 holds for one key, and in part for a set.** Reads left on a core, medians by gap:

  | cores | K | base | gap 0 | gap 1 | gap 10 | gap 100 |
  |---|---|---|---|---|---|---|
  | 1 | 1 | 1,803 reads | 1,761 reads | 1,705 reads | 220 reads | 170 reads |
  | 4 | 1 | 1,767 reads | 1,628 reads | 1,210 reads | 324 reads | 239 reads |
  | 1 | 8 | 7,466 reads | 5,046 reads | 5,485 reads | 1,577 reads | 667 reads |
  | 4 | 8 | 7,220 reads | 2,693 reads | 2,225 reads | 1,136 reads | 926 reads |
  | 1 | 64 | 7,436 reads | 7,494 reads | 7,297 reads | 6,217 reads | 562 reads |
  | 4 | 64 | 7,240 reads | 2,891 reads | 2,689 reads | 2,337 reads | 1,352 reads |

  One key needs more than one device read of lead. A set asked at the write's own instant already gains, except at 1 core with 64 keys.
  `[assumed]`: the write reads its keys in turn, and the askers overtake it.
- **H3's `SELECT` half holds at K = 64**: one `SELECT` leaves 7,153 reads on a core at 4 cores, the base 7,240, and the keys shared over 8 connections 2,337. At K = 8 the direction is the
  same (3,129 to 5,958 against 1,086 to 1,156), its size inflated by two stalled slices.
- **A half-wrong ask** (C10) leaves 1,166 of 1,767 reads at K = 1 and 4,596 of 7,220 at K = 8: it keeps about half of the gain. Its cost to others is H4's, S4's to read.

**The count is the instance's**, the askers' own reads included: a read the operating system's cache answers, and every read of a `SELECT` past its eight refusals,
is made on an asker's core and counted. The writer's own share is lower by an amount not measured.

## Waits (last run)

Round 3 of run 3, ASH at 100 ms. A selection of its 24 slices; the rest is in `run3.json`. Times are `sys.wait_stats`' instance rows over the slice of 4 s; `idle.*` left out, a dash is below 20 ms.
Not collected: `sys.wait_histogram`, `sys.lock_waits`, `ash_busy` and the dropped count, and either view by core.

| slice | page reads | `sched.run_queue` | `sysio.checkpoint` | `sysio.wal_write` | ASH samples: `RUNNABLE` / `io.page_read` / `sysio.*` |
|---|---|---|---|---|---|
| A, K = 1 | 1,767 reads, 230 ms | 362 ms | - | - | 78 / 0 / 0 samples |
| B100, K = 1 | 1,817 reads, 295 ms | 227 ms | - | - | 115 / 0 / 0 samples |
| A, K = 8 | 7,220 reads, 616 ms | 142 ms | - | - | 36 / 0 / 0 samples |
| B100, K = 8 | 8,620 reads, 2,927 ms | 500 ms | - | - | 91 / 32 / 0 samples |
| A, K = 64 | 7,228 reads, 658 ms | 731 ms | 192 ms | - | 43 / 0 / 3 samples |
| B100, K = 64 | 7,844 reads, 4,370 ms | 1,547 ms | - | - | 43 / 52 / 0 samples |
| O10, K = 64 | 8,213 reads, 705 ms | 476 ms | 108 ms | - | 48 / 3 / 2 samples |
| TA, K = 1 | 16,636 reads, 2,115 ms | 396 ms | 1,000 ms | 79 ms | 46 / 0 / 11 samples |
| TB, K = 1 | 44,409 reads, 2,688 ms | 157 ms | - | - | 49 / 20 / 0 samples |
| TA, K = 8 | 16,203 reads, 2,953 ms | 2,326 ms | 221 ms | 76 ms | 68 / 0 / 4 samples |
| TB, K = 8 | 54,380 reads, 14,481 ms | 1,747 ms | 50 ms | 335 ms | 92 / 143 / 4 samples |

- **A closed writer with nothing asked spends 53 % (K = 1) and 74 % (K = 8) of the slice in page reads.** Under TB the reads are the askers', parked and overlapping, which is why they add up to more than the slice.
- **ASH does not see a read that holds its core**: A at K = 8 spends 616 ms in reads and has no `io.page_read` sample. The sampler runs between polls `[source-read]` (`docs/spec/wait-events.md:37`),
  and shows a running task as `RUNNABLE`. The time beside the count is the figure to read.
- **The stalls have more than one cause.** Some are slow page reads: TA at K = 8 in round 1 made 4,320 reads of 751 µs each, where the probe reads 49. Some are the checkpoint's: 2,466 ms in O10 at K = 64, round 2.
  The 3.05 s statement of TA at K = 1, round 2, is accounted for by neither: its slice has 540 ms of reads, 501 of run queue and 412 of `sysio.*`. `[assumed]`: write-back left by the slice before, and
  the scope's own limits, dirty pages throttled and memory reclaimed inside a write. Telling them apart takes a run outside such a scope.

## Insight

A cold write by key pays for its reads one after another on its core. An ask buys their overlap, so the gain comes with the size of the set, and a set is what a plain `SELECT` cannot ask for: it reads its keys in turn and gains nothing at 64.

## What this does not say

- Nothing at C01 to C04, where the archive bounds the gain at 1.3 to 1.5 % (order §1.3).
- Nothing with a sync a commit, which would shrink every ratio in §3.
- At K = 64 eight askers still read eight keys each in turn: B is below what a `WARM` could reach.
