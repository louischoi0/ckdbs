| cell | commits | `w3_sync_wait` + `w4_sync` a commit | `w1_drain` + `w2_flush` + `w5_resume` a commit |
|---|---|---|---|
| c1-a1 | 70,445 commits | 8,981 µs (`w3` 3,967 µs, `w4` 5,014 µs) | 102 µs |
| c1-b | 69,707 commits | 8,862 µs (`w3` 3,963 µs, `w4` 4,899 µs) | 99 µs |
| c1-a2 | 69,972 commits | 8,979 µs (`w3` 4,056 µs, `w4` 4,923 µs) | 104 µs |
| c2-a1 | 85,673 commits | 6,004 µs (`w3` 3,340 µs, `w4` 2,664 µs) | 367 µs |
| c2-b | 96,672 commits | 4,061 µs (`w3` 2,780 µs, `w4` 1,281 µs) | 474 µs |
| c2-a2 | 83,456 commits | 6,350 µs (`w3` 3,992 µs, `w4` 2,358 µs) | 564 µs |
| c4-a1 | 111,938 commits | 4,582 µs (`w3` 3,143 µs, `w4` 1,439 µs) | 66 µs |
| c4-b | 75,365 commits | 5,433 µs (`w3` 3,838 µs, `w4` 1,596 µs) | 235 µs |
| c4-a2 | 88,086 commits | 6,848 µs (`w3` 4,726 µs, `w4` 2,123 µs) | 80 µs |
| c8-a1 | 71,995 commits | 9,105 µs (`w3` 5,658 µs, `w4` 3,447 µs) | 57 µs |
| c8-b | 37,292 commits | 15,608 µs (`w3` 8,009 µs, `w4` 7,600 µs) | 561 µs |
| c8-a2 | 34,894 commits | 22,295 µs (`w3` 9,788 µs, `w4` 12,507 µs) | 82 µs |
| c4s-a | 51,076 commits | 7,899 µs (`w3` 4,808 µs, `w4` 3,090 µs) | 75 µs |
| c4s-b | 37,024 commits | 7,966 µs (`w3` 6,081 µs, `w4` 1,885 µs) | 381 µs |
| c4r-a | 0 parked commits (`relaxed` parks none) | - | - |
| c4r-b | 0 parked commits (`relaxed` parks none) | - | - |
