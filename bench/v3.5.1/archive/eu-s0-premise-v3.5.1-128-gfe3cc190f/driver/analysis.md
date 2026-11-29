## A. Per cell, per kind (whole run, sys.* excluded)

| cell | kind | calls | shapes | c_k cpu_us/call | compile_us/call (stats; n/a where NULL) | spike exec::Compile | spike CompileWhere | spike written_first (n calls) | spike resolve | spike materialize |
|---|---|---|---|---|---|---|---|---|---|---|
| s0_c1 | select | 1235 | 5 | 205.71 | 3.52 | 2.417 (n=1235) | 0.000 (n=0) | 0.000 (n=0) | 0.117 (n=1235) | 0.449 (n=1262) |
| s0_c1 | update | 160216 | 1 | 4.93 | 1.47 | 0.000 (n=0) | 0.267 (n=160216) | 0.000 (n=0) | 0.000 (n=0) | 0.263 (n=160216) |
| s0_c1 | insert | 201263 | 5 | 5.98 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.221 (n=201263) |
| s1_c1 | select | 4035 | 20 | 99.98 | 2.38 | 1.857 (n=4035) | 0.000 (n=0) | 0.099 (n=249) | 0.140 (n=7905) | 0.216 (n=4315) |
| s1_c1 | insert | 29958 | 8 | 3.41 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.151 (n=29958) |
| s2_c1 | select | 14499 | 9 | 21.32 | 1.47 | 1.013 (n=14499) | 0.000 (n=0) | 0.019 (n=160) | 0.069 (n=14659) | 0.180 (n=14525) |
| s2_c1 | update | 6100 | 2 | 3.23 | 1.03 | 0.000 (n=0) | 0.231 (n=6100) | 0.000 (n=0) | 0.000 (n=0) | 0.229 (n=6100) |
| s2_c1 | insert | 24708 | 8 | 4.16 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.161 (n=24708) |
| s3_c1 | select | 2698 | 15 | 29.63 | 1.64 | 1.245 (n=2698) | 0.000 (n=0) | 0.114 (n=241) | 0.087 (n=3360) | 0.153 (n=2789) |
| s3_c1 | insert | 19024 | 4 | 4.64 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.187 (n=19024) |
| s4_c1 | select | 7932 | 18 | 60.62 | 1.22 | 0.823 (n=7932) | 0.000 (n=0) | 0.000 (n=0) | 0.074 (n=7932) | 0.140 (n=8018) |
| s4_c1 | insert | 62920 | 10 | 2.08 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.097 (n=62920) |
| s5_c1 | select | 805449 | 20 | 3.80 | 1.30 | 0.809 (n=805449) | 0.000 (n=0) | 0.000 (n=4) | 0.074 (n=808197) | 0.168 (n=805489) |
| s5_c1 | update | 462498 | 8 | 5.81 | 2.23 | 0.000 (n=0) | 0.188 (n=470665) | 0.000 (n=0) | 0.000 (n=0) | 0.655 (n=470665) |
| s5_c1 | insert | 650868 | 9 | 3.87 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.226 (n=650868) |
| s5_c1 | delete | 27451 | 1 | 3.28 | 1.06 | 0.000 (n=0) | 0.185 (n=27642) | 0.000 (n=0) | 0.000 (n=0) | 0.212 (n=27642) |
| s0_c4 | select | 1235 | 5 | 236.90 | 3.54 | 2.467 (n=1235) | 0.000 (n=0) | 0.000 (n=0) | 0.247 (n=1235) | 0.450 (n=1262) |
| s0_c4 | update | 181060 | 1 | 4.21 | 1.15 | 0.000 (n=0) | 0.169 (n=181060) | 0.000 (n=0) | 0.000 (n=0) | 0.204 (n=181060) |
| s0_c4 | insert | 222107 | 5 | 6.27 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.213 (n=222107) |
| s1_c4 | select | 4035 | 20 | 105.33 | 2.44 | 1.908 (n=4035) | 0.000 (n=0) | 0.068 (n=224) | 0.164 (n=7905) | 0.256 (n=4315) |
| s1_c4 | insert | 29958 | 8 | 3.76 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.148 (n=29958) |
| s2_c4 | select | 14499 | 9 | 24.59 | 1.57 | 1.103 (n=14499) | 0.000 (n=0) | 0.021 (n=160) | 0.081 (n=14659) | 0.184 (n=14525) |
| s2_c4 | update | 6100 | 2 | 3.72 | 1.09 | 0.000 (n=0) | 0.238 (n=6100) | 0.000 (n=0) | 0.000 (n=0) | 0.245 (n=6100) |
| s2_c4 | insert | 24708 | 8 | 4.55 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.161 (n=24708) |
| s3_c4 | select | 2698 | 15 | 33.27 | 1.70 | 1.288 (n=2698) | 0.000 (n=0) | 0.131 (n=280) | 0.092 (n=3360) | 0.176 (n=2789) |
| s3_c4 | insert | 19024 | 4 | 11.87 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.476 (n=19024) |
| s4_c4 | select | 7932 | 18 | 63.06 | 1.17 | 0.782 (n=7932) | 0.000 (n=0) | 0.000 (n=0) | 0.072 (n=7932) | 0.142 (n=8018) |
| s4_c4 | insert | 62920 | 10 | 2.29 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.096 (n=62920) |
| s5_c4 | select | 1391563 | 20 | 5.69 | 1.53 | 0.981 (n=1391563) | 0.000 (n=0) | 0.000 (n=11) | 0.082 (n=1396069) | 0.188 (n=1391603) |
| s5_c4 | update | 796325 | 8 | 9.56 | 2.51 | 0.000 (n=0) | 0.206 (n=804554) | 0.000 (n=0) | 0.000 (n=0) | 0.681 (n=804554) |
| s5_c4 | insert | 912984 | 9 | 6.27 | NULL | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.000 (n=0) | 0.250 (n=912984) |
| s5_c4 | delete | 45594 | 1 | 4.81 | 1.03 | 0.000 (n=0) | 0.182 (n=45984) | 0.000 (n=0) | 0.000 (n=0) | 0.182 (n=45984) |

## B. Shares r_k/c_k and W per cut


### cores=1, pooled over all six cells (call-weighted)

| cut | select r (us) | update r (us) | insert r (us) | delete r (us) | select share | update share | insert share | delete share | W | covered weight |
|---|---|---|---|---|---|---|---|---|---|---|
| c_k (cpu_us/call), calls | 5.49 (835848) | 5.56 (628814) | 4.19 (988741) | 3.28 (27451) | | | | | | |
| P1 written-first | 0.001 | 0.000 | 0.000 | 0.000 | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 1.00 |
| P2 resolve | 0.075 | 0.000 | 0.000 | 0.000 | 1.4% | 0.0% | 0.0% | 0.0% | 0.6% | 1.00 |
| P3a exec::Compile (SELECT only) | 0.822 | 0.000 | 0.000 | 0.000 | 15.0% | 0.0% | 0.0% | 0.0% | 6.7% | 1.00 |
| P3b +CompileWhere (upd/del) | 0.822 | 0.208 | 0.000 | 0.185 | 15.0% | 3.7% | 0.0% | 5.7% | 8.2% | 1.00 |
| materialize (kept parse) | 0.169 | 0.551 | 0.212 | 0.212 | 3.1% | 9.9% | 5.1% | 6.5% | 5.5% | 1.00 |
| stats compile_us/call (compile_us column) | 1.31 | 2.03 | - | 1.06 | 23.9% | 36.5% | - | 32.4% | | |

### cores=4, pooled over all six cells (call-weighted)

| cut | select r (us) | update r (us) | insert r (us) | delete r (us) | select share | update share | insert share | delete share | W | covered weight |
|---|---|---|---|---|---|---|---|---|---|---|
| c_k (cpu_us/call), calls | 6.74 (1421962) | 8.54 (983485) | 6.07 (1271701) | 4.81 (45594) | | | | | | |
| P1 written-first | 0.001 | 0.000 | 0.000 | 0.000 | 0.0% | 0.0% | 0.0% | 0.0% | 0.0% | 1.00 |
| P2 resolve | 0.083 | 0.000 | 0.000 | 0.000 | 1.2% | 0.0% | 0.0% | 0.0% | 0.6% | 1.00 |
| P3a exec::Compile (SELECT only) | 0.986 | 0.000 | 0.000 | 0.000 | 14.6% | 0.0% | 0.0% | 0.0% | 6.6% | 1.00 |
| P3b +CompileWhere (upd/del) | 0.986 | 0.199 | 0.000 | 0.182 | 14.6% | 2.3% | 0.0% | 3.8% | 7.5% | 1.00 |
| materialize (kept parse) | 0.188 | 0.591 | 0.235 | 0.182 | 2.8% | 6.9% | 3.9% | 3.8% | 4.1% | 1.00 |
| stats compile_us/call (compile_us column) | 1.53 | 2.25 | - | 1.03 | 22.7% | 26.3% | - | 21.3% | | |

### cores=1, driver-mix pool (SELECT from s1,s3,s4; UPDATE/INSERT/DELETE from s0,s2,s5)

| cut | select r (us) | update r (us) | insert r (us) | delete r (us) | select share | update share | insert share | delete share | W | covered weight |
|---|---|---|---|---|---|---|---|---|---|---|
| c_k (cpu_us/call), calls | 65.75 (14665) | 5.56 (628814) | 4.36 (876839) | 3.28 (27451) | | | | | | |
| P1 written-first | 0.048 | 0.000 | 0.000 | 0.000 | 0.1% | 0.0% | 0.0% | 0.0% | 0.0% | 1.00 |
| P2 resolve | 0.095 | 0.000 | 0.000 | 0.000 | 0.1% | 0.0% | 0.0% | 0.0% | 0.1% | 1.00 |
| P3a exec::Compile (SELECT only) | 1.185 | 0.000 | 0.000 | 0.000 | 1.8% | 0.0% | 0.0% | 0.0% | 0.8% | 1.00 |
| P3b +CompileWhere (upd/del) | 1.185 | 0.208 | 0.000 | 0.185 | 1.8% | 3.7% | 0.0% | 5.7% | 2.3% | 1.00 |
| materialize (kept parse) | 0.163 | 0.551 | 0.223 | 0.212 | 0.2% | 9.9% | 5.1% | 6.5% | 4.3% | 1.00 |
| stats compile_us/call (compile_us column) | 1.62 | 2.03 | - | 1.06 | 2.5% | 36.5% | - | 32.4% | | |

### cores=4, driver-mix pool (SELECT from s1,s3,s4; UPDATE/INSERT/DELETE from s0,s2,s5)

| cut | select r (us) | update r (us) | insert r (us) | delete r (us) | select share | update share | insert share | delete share | W | covered weight |
|---|---|---|---|---|---|---|---|---|---|---|
| c_k (cpu_us/call), calls | 69.21 (14665) | 8.54 (983485) | 6.23 (1159799) | 4.81 (45594) | | | | | | |
| P1 written-first | 0.043 | 0.000 | 0.000 | 0.000 | 0.1% | 0.0% | 0.0% | 0.0% | 0.0% | 1.00 |
| P2 resolve | 0.101 | 0.000 | 0.000 | 0.000 | 0.1% | 0.0% | 0.0% | 0.0% | 0.1% | 1.00 |
| P3a exec::Compile (SELECT only) | 1.185 | 0.000 | 0.000 | 0.000 | 1.7% | 0.0% | 0.0% | 0.0% | 0.8% | 1.00 |
| P3b +CompileWhere (upd/del) | 1.185 | 0.199 | 0.000 | 0.182 | 1.7% | 2.3% | 0.0% | 3.8% | 1.7% | 1.00 |
| materialize (kept parse) | 0.179 | 0.591 | 0.241 | 0.182 | 0.3% | 6.9% | 3.9% | 3.8% | 3.0% | 1.00 |
| stats compile_us/call (compile_us column) | 1.62 | 2.25 | - | 1.03 | 2.3% | 26.3% | - | 21.3% | | |

## C. Per-cell W (cells holding all four kinds show covered weight 1.00)

| cell | P1 written-first | P2 resolve | P3a exec::Compile (SELECT only) | P3b +CompileWhere (upd/del) | materialize (kept parse) |
|---|---|---|---|---|---|
| s0_c1 | 0.0% (cov 0.90) | 0.0% (cov 0.90) | 0.5% (cov 0.90) | 1.9% (cov 0.90) | 2.2% (cov 0.90) |
| s1_c1 | 0.0% (cov 0.65) | 0.1% (cov 0.65) | 0.8% (cov 0.65) | 0.8% (cov 0.65) | 1.0% (cov 0.65) |
| s2_c1 | 0.0% (cov 0.90) | 0.1% (cov 0.90) | 2.1% (cov 0.90) | 3.9% (cov 0.90) | 2.9% (cov 0.90) |
| s3_c1 | 0.2% (cov 0.65) | 0.1% (cov 0.65) | 1.9% (cov 0.65) | 1.9% (cov 0.65) | 1.0% (cov 0.65) |
| s4_c1 | 0.0% (cov 0.65) | 0.1% (cov 0.65) | 0.6% (cov 0.65) | 0.6% (cov 0.65) | 1.0% (cov 0.65) |
| s5_c1 | 0.0% (cov 1.00) | 0.9% (cov 1.00) | 9.6% (cov 1.00) | 11.0% (cov 1.00) | 6.6% (cov 1.00) |
| s0_c4 | 0.0% (cov 0.90) | 0.0% (cov 0.90) | 0.5% (cov 0.90) | 1.5% (cov 0.90) | 2.0% (cov 0.90) |
| s1_c4 | 0.0% (cov 0.65) | 0.1% (cov 0.65) | 0.8% (cov 0.65) | 0.8% (cov 0.65) | 0.9% (cov 0.65) |
| s2_c4 | 0.0% (cov 0.90) | 0.1% (cov 0.90) | 2.0% (cov 0.90) | 3.6% (cov 0.90) | 2.7% (cov 0.90) |
| s3_c4 | 0.2% (cov 0.65) | 0.1% (cov 0.65) | 1.7% (cov 0.65) | 1.7% (cov 0.65) | 1.0% (cov 0.65) |
| s4_c4 | 0.0% (cov 0.65) | 0.1% (cov 0.65) | 0.6% (cov 0.65) | 0.6% (cov 0.65) | 0.9% (cov 0.65) |
| s5_c4 | 0.0% (cov 1.00) | 0.7% (cov 1.00) | 7.8% (cov 1.00) | 8.7% (cov 1.00) | 4.4% (cov 1.00) |

## D. Per-cell share table, every cut and kind (cpu line)

| cell | kind | P1 | P2 | P3 (compile or CompileWhere) | materialize | stats compile_us |
|---|---|---|---|---|---|---|
| s0_c1 | select | 0.0% | 0.1% | 1.2% | 0.2% | 1.7% |
| s0_c1 | update | 0.0% | 0.0% | 5.4% | 5.3% | 29.8% |
| s0_c1 | insert | 0.0% | 0.0% | 0.0% | 3.7% | - |
| s1_c1 | select | 0.1% | 0.1% | 1.9% | 0.2% | 2.4% |
| s1_c1 | insert | 0.0% | 0.0% | 0.0% | 4.4% | - |
| s2_c1 | select | 0.1% | 0.3% | 4.8% | 0.8% | 6.9% |
| s2_c1 | update | 0.0% | 0.0% | 7.2% | 7.1% | 31.9% |
| s2_c1 | insert | 0.0% | 0.0% | 0.0% | 3.9% | - |
| s3_c1 | select | 0.4% | 0.3% | 4.2% | 0.5% | 5.5% |
| s3_c1 | insert | 0.0% | 0.0% | 0.0% | 4.0% | - |
| s4_c1 | select | 0.0% | 0.1% | 1.4% | 0.2% | 2.0% |
| s4_c1 | insert | 0.0% | 0.0% | 0.0% | 4.7% | - |
| s5_c1 | select | 0.0% | 2.0% | 21.3% | 4.4% | 34.3% |
| s5_c1 | update | 0.0% | 0.0% | 3.2% | 11.3% | 38.5% |
| s5_c1 | insert | 0.0% | 0.0% | 0.0% | 5.9% | - |
| s5_c1 | delete | 0.0% | 0.0% | 5.7% | 6.5% | 32.4% |
| s0_c4 | select | 0.0% | 0.1% | 1.0% | 0.2% | 1.5% |
| s0_c4 | update | 0.0% | 0.0% | 4.0% | 4.8% | 27.3% |
| s0_c4 | insert | 0.0% | 0.0% | 0.0% | 3.4% | - |
| s1_c4 | select | 0.1% | 0.2% | 1.8% | 0.2% | 2.3% |
| s1_c4 | insert | 0.0% | 0.0% | 0.0% | 3.9% | - |
| s2_c4 | select | 0.1% | 0.3% | 4.5% | 0.7% | 6.4% |
| s2_c4 | update | 0.0% | 0.0% | 6.4% | 6.6% | 29.4% |
| s2_c4 | insert | 0.0% | 0.0% | 0.0% | 3.5% | - |
| s3_c4 | select | 0.4% | 0.3% | 3.9% | 0.5% | 5.1% |
| s3_c4 | insert | 0.0% | 0.0% | 0.0% | 4.0% | - |
| s4_c4 | select | 0.0% | 0.1% | 1.2% | 0.2% | 1.9% |
| s4_c4 | insert | 0.0% | 0.0% | 0.0% | 4.2% | - |
| s5_c4 | select | 0.0% | 1.5% | 17.3% | 3.3% | 26.9% |
| s5_c4 | update | 0.0% | 0.0% | 2.2% | 7.1% | 26.2% |
| s5_c4 | insert | 0.0% | 0.0% | 0.0% | 4.0% | - |
| s5_c4 | delete | 0.0% | 0.0% | 3.8% | 3.8% | 21.3% |

## E. Repeat census: calls per shape row (SELECT/UPDATE/INSERT/DELETE, sys.* excluded)

| cell | shapes | calls | mean calls/shape | median | shapes < 10 calls | calls in shapes < 10 | min | max |
|---|---|---|---|---|---|---|---|---|
| s0_c1 | 11 | 362714 | 32974 | 1032 | 3 | 3 | 1 | 160216 |
| s1_c1 | 28 | 33993 | 1214 | 52 | 9 | 24 | 1 | 10086 |
| s2_c1 | 19 | 45307 | 2385 | 1135 | 0 | 0 | 12 | 16923 |
| s3_c1 | 19 | 21722 | 1143 | 220 | 4 | 6 | 1 | 10006 |
| s4_c1 | 28 | 70852 | 2530 | 418 | 6 | 22 | 2 | 10260 |
| s5_c1 | 38 | 1946266 | 51218 | 26455 | 9 | 13 | 1 | 473601 |
| s0_c4 | 11 | 404402 | 36764 | 1032 | 3 | 3 | 1 | 181060 |
| s1_c4 | 28 | 33993 | 1214 | 52 | 9 | 24 | 1 | 10086 |
| s2_c4 | 19 | 45307 | 2385 | 1135 | 0 | 0 | 12 | 16923 |
| s3_c4 | 19 | 21722 | 1143 | 220 | 4 | 6 | 1 | 10006 |
| s4_c4 | 28 | 70852 | 2530 | 418 | 6 | 22 | 2 | 10260 |
| s5_c4 | 38 | 3146466 | 82802 | 45197 | 9 | 13 | 1 | 675982 |

## F. Client p50 line: single-statement phases (eqbench JSON)

| cell | phase | kind | client p50 us | server cpu_us/op (eqbench) | r P1 | r P2 | r P3 (compile / CompileWhere) | share of p50: P2 | share of p50: P3 | share of p50: compile_us(stats) |
|---|---|---|---|---|---|---|---|---|---|---|
| s0_c1 | trade-insert | insert | 140.02 | - | 0.000 | 0.000 | 0.000 | 0.0% | 0.0% | - |
| s0_c1 | account-update | update | 138.36 | - | 0.000 | 0.000 | 0.267 | 0.0% | 0.2% | 1.1% |
| s1_c1 | read-bar-lookup | select | 19.26 | 6.70 | 0.099 | 0.140 | 1.857 | 0.7% | 9.6% | 12.3% |
| s1_c1 | read-bar-range | select | 64.91 | 41.53 | 0.099 | 0.140 | 1.857 | 0.2% | 2.9% | 3.7% |
| s1_c1 | read-join-point | select | 21.44 | 8.77 | 0.099 | 0.140 | 1.857 | 0.7% | 8.7% | 11.1% |
| s1_c1 | qps-bar-lookup-warm | select | 30.67 | 9.75 | 0.099 | 0.140 | 1.857 | 0.5% | 6.1% | 7.8% |
| s1_c1 | qps-point-join-warm | select | 23.72 | 8.88 | 0.099 | 0.140 | 1.857 | 0.6% | 7.8% | 10.0% |
| s3_c1 | pk-user | select | 30.60 | 7.37 | 0.114 | 0.087 | 1.245 | 0.3% | 4.1% | 5.4% |
| s3_c1 | loans-by-user | select | 22.28 | 8.93 | 0.114 | 0.087 | 1.245 | 0.4% | 5.6% | 7.4% |
| s3_c1 | join-loan-user | select | 18.60 | 11.86 | 0.114 | 0.087 | 1.245 | 0.5% | 6.7% | 8.8% |
| s4_c1 | tape200[declared] | select | 15.32 | 8.51 | 0.000 | 0.074 | 0.823 | 0.5% | 5.4% | 8.0% |
| s4_c1 | pk[declared] | select | 12.83 | 6.04 | 0.000 | 0.074 | 0.823 | 0.6% | 6.4% | 9.5% |
| s0_c4 | trade-insert | insert | 145.98 | - | 0.000 | 0.000 | 0.000 | 0.0% | 0.0% | - |
| s0_c4 | account-update | update | 144.22 | - | 0.000 | 0.000 | 0.169 | 0.0% | 0.1% | 0.8% |
| s1_c4 | read-bar-lookup | select | 15.10 | 7.20 | 0.068 | 0.164 | 1.908 | 1.1% | 12.6% | 16.2% |
| s1_c4 | read-bar-range | select | 69.53 | 43.86 | 0.068 | 0.164 | 1.908 | 0.2% | 2.7% | 3.5% |
| s1_c4 | read-join-point | select | 18.21 | 9.43 | 0.068 | 0.164 | 1.908 | 0.9% | 10.5% | 13.4% |
| s1_c4 | qps-bar-lookup-warm | select | 21.03 | 7.19 | 0.068 | 0.164 | 1.908 | 0.8% | 9.1% | 11.6% |
| s1_c4 | qps-point-join-warm | select | 27.23 | 10.49 | 0.068 | 0.164 | 1.908 | 0.6% | 7.0% | 9.0% |
| s3_c4 | pk-user | select | 29.41 | 8.81 | 0.131 | 0.092 | 1.288 | 0.3% | 4.4% | 5.8% |
| s3_c4 | loans-by-user | select | 22.76 | 9.49 | 0.131 | 0.092 | 1.288 | 0.4% | 5.7% | 7.5% |
| s3_c4 | join-loan-user | select | 18.79 | 13.11 | 0.131 | 0.092 | 1.288 | 0.5% | 6.9% | 9.0% |
| s4_c4 | tape200[declared] | select | 22.52 | 11.33 | 0.000 | 0.072 | 0.782 | 0.3% | 3.5% | 5.2% |
| s4_c4 | pk[declared] | select | 14.85 | 6.90 | 0.000 | 0.072 | 0.782 | 0.5% | 5.3% | 7.9% |

### s5 transaction phases (client p50 of a whole transaction; r summed over the transaction's statements is not separable by kind from the spike)

| cell | phase | ops | client p50 us | server cpu_us/op |
|---|---|---|---|---|
| s5_c1 | new-order | 300 | 865.40 | 387.41 |
| s5_c1 | payment | 300 | 240.54 | 66.13 |
| s5_c1 | order-status | 300 | 69.63 | 31.25 |
| s5_c1 | delivery | 300 | 1184.73 | 571.79 |
| s5_c1 | stock-level | 300 | 113.09 | 86.22 |
| s5_c1 | mix | 60349 | 1284.82 | 216.08 |
| s5_c4 | new-order | 300 | 865.94 | 435.37 |
| s5_c4 | payment | 300 | 235.80 | 74.73 |
| s5_c4 | order-status | 300 | 63.97 | 34.25 |
| s5_c4 | delivery | 300 | 1274.80 | 879.48 |
| s5_c4 | stock-level | 300 | 114.44 | 92.45 |
| s5_c4 | mix | 105114 | 675.07 | 329.84 |

## G. cores=4 / cores=1 per-call ratios

| scenario | kind | c_k c4/c1 | stats compile_us/call c1 | c4 | ratio | spike P3 (compile or CompileWhere) us/call c1 | c4 | ratio |
|---|---|---|---|---|---|---|---|---|
| s0 | select | 1.15 | 3.52 | 3.54 | 1.01 | 2.417 | 2.467 | 1.02 |
| s0 | update | 0.85 | 1.47 | 1.15 | 0.78 | 0.267 | 0.169 | 0.63 |
| s0 | insert | 1.05 | - | - | - | 0.000 | 0.000 | - |
| s1 | select | 1.05 | 2.38 | 2.44 | 1.03 | 1.857 | 1.908 | 1.03 |
| s1 | insert | 1.10 | - | - | - | 0.000 | 0.000 | - |
| s2 | select | 1.15 | 1.47 | 1.57 | 1.07 | 1.013 | 1.103 | 1.09 |
| s2 | update | 1.15 | 1.03 | 1.09 | 1.06 | 0.231 | 0.238 | 1.03 |
| s2 | insert | 1.09 | - | - | - | 0.000 | 0.000 | - |
| s3 | select | 1.12 | 1.64 | 1.70 | 1.03 | 1.245 | 1.288 | 1.03 |
| s3 | insert | 2.56 | - | - | - | 0.000 | 0.000 | - |
| s4 | select | 1.04 | 1.22 | 1.17 | 0.96 | 0.823 | 0.782 | 0.95 |
| s4 | insert | 1.10 | - | - | - | 0.000 | 0.000 | - |
| s5 | select | 1.50 | 1.30 | 1.53 | 1.17 | 0.809 | 0.981 | 1.21 |
| s5 | update | 1.65 | 2.23 | 2.51 | 1.12 | 0.188 | 0.206 | 1.10 |
| s5 | insert | 1.62 | - | - | - | 0.000 | 0.000 | - |
| s5 | delete | 1.47 | 1.06 | 1.03 | 0.97 | 0.185 | 0.182 | 0.98 |

Pooled (all six cells):

| kind | cpu/call c1 | c4 | ratio | stats compile/call c1 | c4 | ratio | spike P3 us/call c1 | c4 | ratio |
|---|---|---|---|---|---|---|---|---|---|
| select | 5.49 | 6.74 | 1.23 | 1.31 | 1.53 | 1.17 | 0.822 | 0.986 | 1.20 |
| update | 5.56 | 8.54 | 1.54 | 2.03 | 2.25 | 1.11 | 0.208 | 0.199 | 0.96 |
| insert | 4.19 | 6.07 | 1.45 | - | - | - | 0.000 | 0.000 | - |
| delete | 3.28 | 4.81 | 1.47 | 1.06 | 1.03 | 0.97 | 0.185 | 0.182 | 0.98 |

## H. Spike overhead (s5, cores=1, plain vs spike, interleaved P1 S1 P2 S2)

| run | binary | new_orders_per_minute | mix p50 us | select compile_us/call | update compile_us/call | delete compile_us/call | select cpu/call | update cpu/call | insert cpu/call | delete cpu/call |
|---|---|---|---|---|---|---|---|---|---|---|
| ov_P1 | plain | 48272 | 1306.74 | 1.21 | 2.17 | 0.99 | 3.65 | 5.68 | 3.80 | 3.14 |
| ov_S1 | spike | 52903 | 1305.09 | 1.33 | 2.24 | 1.06 | 3.80 | 5.80 | 3.87 | 3.27 |
| ov_P2 | plain | 49529 | 1316.46 | 1.22 | 2.16 | 1.00 | 3.66 | 5.64 | 3.80 | 3.16 |
| ov_S2 | spike | 52978 | 1271.05 | 1.30 | 2.22 | 1.06 | 3.79 | 5.78 | 3.85 | 3.29 |
| s5_c1 | spike | 53534 | 1284.82 | 1.30 | 2.23 | 1.06 | 3.80 | 5.81 | 3.87 | 3.28 |

## I. Per-shape rows (calls >= 100, non-insert, sys.* excluded): compile_us/call, cpu_us/call, share

| cell | kind | calls | compile_us/call | cpu_us/call | compile share | shape (first 90 chars) |
|---|---|---|---|---|---|---|
| s0_c1 | select | 200 | 1.75 | 4.12 | 43% | SELECT id                        balance                             asset_qty   trade_cou |
| s0_c1 | select | 1032 | 3.87 | 241.53 | 2% | SELECT id                        user_id                               balance             |
| s0_c1 | update | 160216 | 1.47 | 4.93 | 30% | UPDATE s0_accounts SET balance = 100000000                  asset_qty = 0          trade_c |
| s1_c1 | select | 211 | 4.07 | 18.42 | 22% | SELECT r.period_no                       r.pnl_bp                                          |
| s1_c1 | select | 472 | 1.04 | 2.65 | 39% | SELECT * FROM s1_daily_bars WHERE id = 890 |
| s1_c1 | select | 472 | 1.10 | 35.97 | 3% | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090 |
| s1_c1 | select | 472 | 1.19 | 105.62 | 1% | SELECT * FROM s1_daily_stats WHERE session_no = 305 |
| s1_c1 | select | 224 | 1.33 | 105.35 | 1% | SELECT symbol_id                       COUNT(*)                                            |
| s1_c1 | select | 189 | 1.83 | 347.56 | 1% | SELECT * FROM s1_daily_stats WHERE symbol_id = 1 |
| s1_c1 | select | 1336 | 3.84 | 117.90 | 3% | SELECT t.symbol_id                       t.ret_bp                                          |
| s1_c1 | select | 472 | 2.11 | 4.40 | 48% | SELECT b.close                       s.ticker   e.code FROM s1_daily_bars AS b JOIN s1_sym |
| s2_c1 | select | 120 | 1.25 | 5.32 | 24% | SELECT status                                                                              |
| s2_c1 | update | 3050 | 0.84 | 2.79 | 30% | UPDATE s2_organizations SET outstanding = 0 WHERE id = 265 |
| s2_c1 | select | 1135 | 1.12 | 191.73 | 1% | SELECT SUM(amount) FROM s2_charges WHERE freight_id = 1796 |
| s2_c1 | select | 100 | 5.00 | 188.40 | 3% | SELECT s2_freights.id                                                                      |
| s2_c1 | select | 220 | 1.15 | 5.94 | 19% | SELECT * FROM s2_freights WHERE operation_id = 248 |
| s2_c1 | select | 3166 | 1.87 | 4.34 | 43% | SELECT org_id                                                                              |
| s2_c1 | update | 3050 | 1.22 | 3.68 | 33% | UPDATE s2_operations SET booked_cbm = 0                                                    |
| s2_c1 | select | 3266 | 1.09 | 2.44 | 45% | SELECT booked_cbm                                                                          |
| s2_c1 | select | 3166 | 1.68 | 7.02 | 24% | SELECT fee_id                                                                              |
| s2_c1 | select | 3266 | 1.26 | 2.80 | 45% | SELECT credit_limit                                                                        |
| s3_c1 | select | 220 | 1.55 | 68.08 | 2% | SELECT user_id                                                                             |
| s3_c1 | select | 220 | 1.13 | 3.09 | 37% | SELECT member_code                                                                         |
| s3_c1 | select | 220 | 1.18 | 3.78 | 31% | SELECT book_id                                                                             |
| s3_c1 | select | 220 | 1.20 | 4.15 | 29% | SELECT title                                                                               |
| s3_c1 | select | 220 | 1.26 | 28.95 | 4% | SELECT title                                                                               |
| s3_c1 | select | 220 | 1.17 | 4.38 | 27% | SELECT user_id                                                                             |
| s3_c1 | select | 490 | 1.16 | 4.54 | 26% | SELECT book_id                                                                             |
| s3_c1 | select | 220 | 4.00 | 8.05 | 50% | SELECT s3_loans.book_id                                                                    |
| s3_c1 | select | 220 | 1.37 | 175.35 | 1% | SELECT user_id                                                                             |
| s3_c1 | select | 221 | 2.65 | 26.26 | 10% | SELECT s3_loans.book_id   s3_users.member_code FROM s3_users JOIN s3_loans ON s3_loans.use |
| s3_c1 | select | 221 | 2.00 | 25.81 | 8% | SELECT id FROM s3_users WHERE id BETWEEN 1 AND 20 AND EXISTS (SELECT s3_loans.id FROM s3_l |
| s4_c1 | select | 418 | 1.13 | 7.52 | 15% | SELECT id                                              symbol                              |
| s4_c1 | select | 418 | 1.15 | 46.26 | 2% | SELECT id                                              symbol                              |
| s4_c1 | select | 2430 | 1.36 | 112.18 | 1% | SELECT id                                              symbol                              |
| s4_c1 | select | 418 | 1.20 | 106.15 | 1% | SELECT id                                              symbol                              |
| s4_c1 | select | 418 | 1.15 | 5.48 | 21% | SELECT id                                              symbol                              |
| s4_c1 | select | 260 | 1.04 | 2.48 | 42% | SELECT id                                              symbol                              |
| s4_c1 | select | 418 | 1.13 | 14.17 | 8% | SELECT id                                              symbol                              |
| s4_c1 | select | 2430 | 1.18 | 49.46 | 2% | SELECT id                                              symbol                              |
| s4_c1 | select | 260 | 1.06 | 2.40 | 44% | SELECT id                                              symbol                              |
| s4_c1 | select | 418 | 1.13 | 4.62 | 24% | SELECT id                                              symbol                              |
| s5_c1 | select | 29959 | 1.89 | 6.44 | 29% | SELECT ol_i_id                                               ol_supply_w_id                |
| s5_c1 | select | 273973 | 1.16 | 3.03 | 38% | SELECT s_quantity              s_dist_info FROM s5_stock WHERE s_key = 2003964 |
| s5_c1 | select | 274265 | 1.31 | 3.11 | 42% | SELECT i_price                                                       i_name                |
| s5_c1 | update | 27255 | 0.96 | 3.56 | 27% | UPDATE s5_orders SET o_carrier_id = 2 WHERE o_key = 2010000701 |
| s5_c1 | select | 2748 | 6.59 | 89.58 | 7% | SELECT COUNT(DISTINCT s5_stock.s_i_id) FROM s5_order_lines JOIN s5_stock ON s5_stock.s_key |
| s5_c1 | select | 53852 | 1.19 | 2.71 | 44% | SELECT w_tax FROM s5_warehouses WHERE w_id = 2 |
| s5_c1 | update | 27395 | 1.23 | 4.13 | 30% | UPDATE s5_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = 207 |
| s5_c1 | select | 27255 | 1.17 | 2.91 | 40% | SELECT o_c_key FROM s5_orders WHERE o_key = 2010000701 |
| s5_c1 | select | 27470 | 1.63 | 10.00 | 16% | SELECT no_key FROM s5_new_orders WHERE no_key >= 2010000000 AND no_key <= 2019999999 ORDER |
| s5_c1 | select | 2704 | 2.84 | 10.32 | 28% | SELECT o_key                                                    o_entry_d   o_carrier_id F |
| s5_c1 | delete | 27451 | 1.06 | 3.28 | 32% | DELETE FROM s5_new_orders WHERE no_key = 2010000701 |
| s5_c1 | update | 26455 | 1.82 | 5.33 | 34% | UPDATE s5_customers SET c_balance = c_balance - 23008                        c_ytd_payment |
| s5_c1 | update | 26455 | 1.33 | 4.85 | 27% | UPDATE s5_warehouses SET w_ytd = w_ytd + 23008 WHERE w_id = 2 |
| s5_c1 | update | 26455 | 1.24 | 4.02 | 31% | UPDATE s5_districts SET d_ytd = d_ytd + 23008 WHERE d_key = 206 |
| s5_c1 | select | 56618 | 1.24 | 2.76 | 45% | SELECT d_tax              d_next_o_id FROM s5_districts WHERE d_key = 207 |
| s5_c1 | update | 27255 | 1.50 | 4.63 | 32% | UPDATE s5_customers SET c_balance = c_balance + 4415122   c_delivery_cnt = c_delivery_cnt  |
| s5_c1 | select | 56554 | 1.37 | 3.23 | 43% | SELECT c_discount                                                       c_last             |
| s5_c1 | update | 27255 | 1.12 | 9.67 | 12% | UPDATE s5_order_lines SET ol_delivery_d = 3000000 WHERE ol_key >= 201000070100 AND ol_key  |
| s5_c1 | update | 273973 | 2.87 | 6.24 | 46% | UPDATE s5_stock SET s_quantity = CASE WHEN s_quantity - 4 >= 10 THEN s_quantity - 4 ELSE s |
| s0_c4 | select | 200 | 2.65 | 6.28 | 42% | SELECT id                        balance                             asset_qty   trade_cou |
| s0_c4 | select | 1032 | 3.69 | 278.04 | 1% | SELECT id                        user_id                               balance             |
| s0_c4 | update | 181060 | 1.15 | 4.21 | 27% | UPDATE s0_accounts SET balance = 100000000                  asset_qty = 0          trade_c |
| s1_c4 | select | 211 | 3.25 | 21.93 | 15% | SELECT r.period_no                       r.pnl_bp                                          |
| s1_c4 | select | 472 | 0.96 | 2.53 | 38% | SELECT * FROM s1_daily_bars WHERE id = 890 |
| s1_c4 | select | 472 | 1.10 | 36.90 | 3% | SELECT * FROM s1_daily_bars WHERE id BETWEEN 890 AND 1090 |
| s1_c4 | select | 472 | 1.22 | 109.05 | 1% | SELECT * FROM s1_daily_stats WHERE session_no = 305 |
| s1_c4 | select | 224 | 1.35 | 108.22 | 1% | SELECT symbol_id                       COUNT(*)                                            |
| s1_c4 | select | 189 | 2.00 | 359.13 | 1% | SELECT * FROM s1_daily_stats WHERE symbol_id = 1 |
| s1_c4 | select | 1336 | 4.21 | 129.72 | 3% | SELECT t.symbol_id                       t.ret_bp                                          |
| s1_c4 | select | 472 | 2.10 | 4.67 | 45% | SELECT b.close                       s.ticker   e.code FROM s1_daily_bars AS b JOIN s1_sym |
| s2_c4 | select | 120 | 1.27 | 5.67 | 22% | SELECT status                                                                              |
| s2_c4 | update | 3050 | 0.91 | 3.28 | 28% | UPDATE s2_organizations SET outstanding = 0 WHERE id = 265 |
| s2_c4 | select | 1135 | 1.22 | 226.76 | 1% | SELECT SUM(amount) FROM s2_charges WHERE freight_id = 1796 |
| s2_c4 | select | 100 | 5.59 | 225.00 | 2% | SELECT s2_freights.id                                                                      |
| s2_c4 | select | 220 | 1.30 | 6.63 | 20% | SELECT * FROM s2_freights WHERE operation_id = 248 |
| s2_c4 | select | 3166 | 1.99 | 4.62 | 43% | SELECT org_id                                                                              |
| s2_c4 | update | 3050 | 1.28 | 4.17 | 31% | UPDATE s2_operations SET booked_cbm = 0                                                    |
| s2_c4 | select | 3266 | 1.16 | 2.64 | 44% | SELECT booked_cbm                                                                          |
| s2_c4 | select | 3166 | 1.77 | 7.47 | 24% | SELECT fee_id                                                                              |
| s2_c4 | select | 3266 | 1.36 | 3.06 | 44% | SELECT credit_limit                                                                        |
| s3_c4 | select | 220 | 1.61 | 74.42 | 2% | SELECT user_id                                                                             |
| s3_c4 | select | 220 | 1.16 | 2.84 | 41% | SELECT member_code                                                                         |
| s3_c4 | select | 220 | 1.20 | 3.88 | 31% | SELECT book_id                                                                             |
| s3_c4 | select | 220 | 1.23 | 4.23 | 29% | SELECT title                                                                               |
| s3_c4 | select | 220 | 1.25 | 31.12 | 4% | SELECT title                                                                               |
| s3_c4 | select | 220 | 1.19 | 4.55 | 26% | SELECT user_id                                                                             |
| s3_c4 | select | 490 | 1.17 | 4.70 | 25% | SELECT book_id                                                                             |
| s3_c4 | select | 220 | 4.13 | 8.40 | 49% | SELECT s3_loans.book_id                                                                    |
| s3_c4 | select | 220 | 1.37 | 203.70 | 1% | SELECT user_id                                                                             |
| s3_c4 | select | 221 | 2.96 | 30.03 | 10% | SELECT s3_loans.book_id   s3_users.member_code FROM s3_users JOIN s3_loans ON s3_loans.use |
| s3_c4 | select | 221 | 2.03 | 28.69 | 7% | SELECT id FROM s3_users WHERE id BETWEEN 1 AND 20 AND EXISTS (SELECT s3_loans.id FROM s3_l |
| s4_c4 | select | 418 | 1.11 | 8.09 | 14% | SELECT id                                              symbol                              |
| s4_c4 | select | 418 | 1.13 | 47.15 | 2% | SELECT id                                              symbol                              |
| s4_c4 | select | 2430 | 1.20 | 117.53 | 1% | SELECT id                                              symbol                              |
| s4_c4 | select | 418 | 1.17 | 105.18 | 1% | SELECT id                                              symbol                              |
| s4_c4 | select | 418 | 1.14 | 5.73 | 20% | SELECT id                                              symbol                              |
| s4_c4 | select | 260 | 1.03 | 2.60 | 40% | SELECT id                                              symbol                              |
| s4_c4 | select | 418 | 1.12 | 14.43 | 8% | SELECT id                                              symbol                              |
| s4_c4 | select | 2430 | 1.18 | 51.64 | 2% | SELECT id                                              symbol                              |
| s4_c4 | select | 260 | 1.03 | 2.45 | 42% | SELECT id                                              symbol                              |
| s4_c4 | select | 418 | 1.29 | 5.61 | 23% | SELECT id                                              symbol                              |
| s5_c4 | select | 49674 | 1.91 | 8.34 | 23% | SELECT ol_i_id                                               ol_supply_w_id                |
| s5_c4 | select | 476354 | 1.28 | 4.87 | 26% | SELECT s_quantity              s_dist_info FROM s5_stock WHERE s_key = 1001347 |
| s5_c4 | select | 476865 | 1.58 | 4.08 | 39% | SELECT i_price                                                       i_name                |
| s5_c4 | update | 45197 | 1.00 | 5.27 | 19% | UPDATE s5_orders SET o_carrier_id = 6 WHERE o_key = 1010000701 |
| s5_c4 | select | 4506 | 7.35 | 137.44 | 5% | SELECT COUNT(DISTINCT s5_stock.s_i_id) FROM s5_order_lines JOIN s5_stock ON s5_stock.s_key |
| s5_c4 | select | 93270 | 1.81 | 5.76 | 31% | SELECT w_tax FROM s5_warehouses WHERE w_id = 1 |
| s5_c4 | update | 47712 | 1.76 | 7.90 | 22% | UPDATE s5_districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = 109 |
| s5_c4 | select | 45197 | 1.35 | 4.05 | 33% | SELECT o_c_key FROM s5_orders WHERE o_key = 1010000701 |
| s5_c4 | select | 45630 | 1.73 | 20.11 | 9% | SELECT no_key FROM s5_new_orders WHERE no_key >= 1010000000 AND no_key <= 1019999999 ORDER |
| s5_c4 | select | 4477 | 3.26 | 13.15 | 25% | SELECT o_key                                                    o_entry_d   o_carrier_id F |
| s5_c4 | delete | 45594 | 1.03 | 4.81 | 21% | DELETE FROM s5_new_orders WHERE no_key = 1010000701 |
| s5_c4 | update | 45556 | 2.13 | 8.70 | 24% | UPDATE s5_customers SET c_balance = c_balance - 257582                       c_ytd_payment |
| s5_c4 | update | 45556 | 1.87 | 9.63 | 19% | UPDATE s5_warehouses SET w_ytd = w_ytd + 257582 WHERE w_id = 1 |
| s5_c4 | update | 45556 | 1.44 | 7.62 | 19% | UPDATE s5_districts SET d_ytd = d_ytd + 257582 WHERE d_key = 109 |
| s5_c4 | select | 97794 | 1.52 | 3.91 | 39% | SELECT d_tax              d_next_o_id FROM s5_districts WHERE d_key = 109 |
| s5_c4 | update | 45197 | 1.65 | 7.12 | 23% | UPDATE s5_customers SET c_balance = c_balance + 4073093   c_delivery_cnt = c_delivery_cnt  |
| s5_c4 | select | 97745 | 1.67 | 4.35 | 38% | SELECT c_discount                                                       c_last             |
| s5_c4 | update | 45197 | 1.12 | 24.78 | 5% | UPDATE s5_order_lines SET ol_delivery_d = 3000000 WHERE ol_key >= 101000070100 AND ol_key  |
| s5_c4 | update | 476354 | 3.14 | 9.18 | 34% | UPDATE s5_stock SET s_quantity = CASE WHEN s_quantity - 3 >= 10 THEN s_quantity - 3 ELSE s |
