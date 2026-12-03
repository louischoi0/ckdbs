import json, collections
r = json.load(open('/home/ukjin/bench-runs/wal-ab-001/h3/m1.json'))
for c, v in r['cores'].items():
    print('cores', c)
    totcpu = 0
    tot = collections.Counter()
    cnt = collections.Counter()
    cores_seen = set()
    for n, cells in v.items():
        if not n.isdigit():
            continue
        for s, cell in cells.items():
            w = cell['waits_last_run']
            totcpu += w['cpu_us'] * w['stmts']
            b = {(x[0], x[1]): x for x in w['wait_stats_before']}
            for x in w['wait_stats']:
                p = b[(x[0], x[1])]
                cores_seen.add(x[0])
                d = int(x[4]) - int(p[4])
                if d or int(x[3]) != int(p[3]):
                    tot[(x[0], x[1])] += d
                    cnt[(x[0], x[1])] += int(x[3]) - int(p[3])
    print(' cores seen', sorted(cores_seen), 'server CPU in blocks (us)', round(totcpu))
    for k, val in sorted(tot.items()):
        print(' ', k, 'total_us', val, 'count', cnt[k])
    print(' ash samples', sum(len(cell['waits_last_run']['ash']) for n, cells in v.items() if n.isdigit() for cell in cells.values()))
    print(' windows', [cell['waits_last_run']['window_s'] for n, cells in v.items() if n.isdigit() for cell in cells.values()])
