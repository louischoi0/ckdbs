import json, statistics as st, collections
r = json.load(open('/home/ukjin/bench-runs/wal-ab-001/h3/m1.json'))
for c, v in r['cores'].items():
    rel = {x: [] for x in ("A2", "Acopy", "B")}
    wr = {x: [] for x in ("A2", "Acopy", "B")}
    allr = {x: [] for x in rel}
    for n, cells in v.items():
        if not n.isdigit():
            continue
        for s, cell in cells.items():
            cpu = cell['cpu_us']
            for x in rel:
                d = [(b - a) for a, b in zip(cpu['A'], cpu[x])]
                m = st.median(d) / st.median(cpu['A']) * 100
                rel[x].append(m)
                if s != 'point':
                    wr[x].append(m)
                allr[x] += [(b - a) / a * 100 for a, b in zip(cpu['A'], cpu[x])]
    f = lambda l: "mean %.2f min %.2f max %.2f" % (st.mean(l), min(l), max(l))
    for x in rel:
        print(c, x, 'cells(15):', f(rel[x]), '| write cells(12):', f(wr[x]))
        a = sorted(allr[x])
        print(c, x, 'pooled rounds n=%d median %.2f mean %.2f sd %.2f sem %.2f' % (
            len(a), st.median(a), st.mean(a), st.stdev(a), st.stdev(a) / len(a) ** .5))
    tot = collections.Counter()
    for n, cells in v.items():
        if not n.isdigit():
            continue
        for s, cell in cells.items():
            w = cell['waits_last_run']
            b = {(x[0], x[1]): x for x in w['wait_stats_before']}
            for x in w['wait_stats']:
                p = b.get((x[0], x[1]))
                d = int(x[4]) - int(p[4])
                if d:
                    tot[(x[1], x[2])] += d
    print(c, 'wait_stats col4 deltas', tot.most_common(8))
print(r['cores']['1']['1000']['insert1']['waits_last_run']['wait_stats'][0])
