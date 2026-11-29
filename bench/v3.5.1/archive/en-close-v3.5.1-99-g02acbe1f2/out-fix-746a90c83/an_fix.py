#!/usr/bin/env python3
import json

print("**Lock waits, five rounds summed** (`app.lock_wait`, all cores, from `sys.wait_stats` after each run)\n")
print("| cell | arm | rounds | lock waits (count) | lock wait total | longest lock wait | rounds with a wait of 900 ms or more | operations over 500 ms | retryable refusals (retried by the client) |")
print("|---|---|---|---|---|---|---|---|---|")
for c in ('hot-2c-relaxed', 'hot-4c-relaxed', 'hot-8c-relaxed', 'hot-4c-group'):
    for arm in ('old', 'new'):
        cnt = tot = mx = big = g5 = ref = 0
        for i in range(1, 6):
            d = json.load(open(f'out-fix/r{i}-{c}-{arm}.json'))
            lw = [x for x in d['wait_stats']['rows'] if x[0] is None and x[1] == 'app.lock_wait'][0]
            cnt += int(lw[3]); tot += int(lw[4]); mx = max(mx, int(lw[5])); big += int(lw[5]) >= 900000
            g5 += d['lat_ns']['n_gt_500ms']; ref += d['refused']
        print(f"| {c} | {arm.upper()} | 5 | {cnt:,} | {tot/1000:,.1f} ms | {mx/1000:,.1f} ms | {big} of 5 | {g5} | {ref:,} |")
print("\n**Per round** (throughput, longest operation, operations over 500 ms, longest lock wait)\n")
print("| cell | arm | round 1 | round 2 | round 3 | round 4 | round 5 |")
print("|---|---|---|---|---|---|---|")
for c in ('hot-2c-relaxed', 'hot-4c-relaxed', 'hot-8c-relaxed', 'hot-4c-group'):
    for arm in ('old', 'new'):
        cells = []
        for i in range(1, 6):
            d = json.load(open(f'out-fix/r{i}-{c}-{arm}.json'))
            l = d['lat_ns']
            lw = [x for x in d['wait_stats']['rows'] if x[0] is None and x[1] == 'app.lock_wait'][0]
            cells.append(f"{d['tps']:,.0f} /s; max {l['max']/1000:,.0f} us; {l['n_gt_500ms']} over 500 ms; lock wait max {int(lw[5])/1000:,.1f} ms")
        print(f"| {c} | {arm.upper()} | " + " | ".join(cells) + " |")
print("\n**Group-durability slow mode, ten rounds** (throughput in thousands /s; operations over 10 ms in brackets)\n")
print("| cell | arm | slow rounds (over 20 operations over 10 ms) | rounds |")
print("|---|---|---|---|")
for c in ('upd-4c-group', 'insert-4c-1000'):
    for arm in ('old', 'new'):
        r = []
print("\n**Runs with an operation over 100 ms**\n")
print("| cell | arm | runs with max over 100 ms | max latency of any run | n over 10 ms (5 runs) |")
print("|---|---|---|---|---|")
for c in ('hot-2c-relaxed','hot-4c-relaxed','hot-8c-relaxed','hot-4c-group','upd-4c-relaxed','upd-1c-1000'):
    for arm in ('old','new'):
        ds=[json.load(open(f'out-fix/r{i}-{c}-{arm}.json')) for i in range(1,6)]
        print(f"| {c} | {arm.upper()} | {sum(d['lat_ns']['max']>100e6 for d in ds)} of 5 | {max(d['lat_ns']['max'] for d in ds)/1000:,.0f} us | {sum(d['lat_ns']['n_gt_10ms'] for d in ds)} |")
