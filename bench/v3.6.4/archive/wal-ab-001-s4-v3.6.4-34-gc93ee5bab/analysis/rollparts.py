import json
D = json.load(open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json'))
print('| cell | rolls | hold | seal | flush | sync gate | sync | sync tail | sync rest | live segments a roll sync looked at (max) | create | header | dirsync |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|')
fi = lambda x: format(int(round(x)), ',')
for t in ('c4r-a', 'c4r-b', 'c4-a1', 'c4-b', 'c4-a2'):
    f = D[t]['fields']
    dl = lambda k: f[k][1] - f[k][0]
    n = dl('wal_rolls')
    print('| %s | %d | %s µs | %s µs | %s µs | %s µs | %s µs | %s µs | %s µs | %s | %s µs | %s µs | %s µs |' % (
        t, n, fi(dl('wal_roll_hold_us') / n), fi(dl('wal_roll_seal_us') / n), fi(dl('wal_roll_flush_us') / n), fi(dl('wal_roll_sync_gate_us') / n),
        fi(dl('wal_roll_sync_us') / n), fi(dl('wal_roll_sync_tail_us') / n), fi(dl('wal_roll_sync_rest_us') / n), f['wal_roll_sync_segments_max'][1],
        fi(dl('wal_roll_create_us') / n), fi(dl('wal_roll_header_us') / n), fi(dl('wal_roll_dirsync_us') / n)))
