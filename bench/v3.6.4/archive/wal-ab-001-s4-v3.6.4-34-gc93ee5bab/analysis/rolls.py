import json
D = json.load(open('/home/ukjin/bench-runs/wal-ab-001/s4/an/derived.json'))
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
print('| cell | rolls | hold a roll (mean) | longest hold in the cell so far | create a roll | body wait a roll | body built inline a roll | header a roll | rename a roll | directory sync a roll | bodies hit / waited / inline |')
print('|---|---|---|---|---|---|---|---|---|---|---|')
for t in CELLS:
    f = D[t]['fields']
    dl = lambda k: f[k][1] - f[k][0]
    n = dl('wal_rolls')
    fi = lambda x: format(int(round(x)), ',')
    print('| %s | %d rolls | %s µs | %s µs | %s µs | %s µs | %s µs | %s µs | %s µs | %s µs | %d / %d / %d |' % (
        t, n, fi(dl('wal_roll_hold_us') / n), fi(f['wal_roll_hold_max_us'][1]), fi(dl('wal_roll_create_us') / n), fi(dl('wal_roll_body_wait_us') / n),
        fi(dl('wal_roll_body_us') / n), fi(dl('wal_roll_header_us') / n), fi(dl('wal_roll_rename_us') / n), fi(dl('wal_roll_dirsync_us') / n),
        dl('wal_roll_body_hit'), dl('wal_roll_body_waited'), dl('wal_roll_body_inline')))
