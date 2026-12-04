import json
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
for t in CELLS:
    L = open(R + t + '/host.txt').read().strip().split('\n')
    w = json.load(open(R + t + '/window.json'))
    k0 = w['server_khz_start']; k1 = w['server_khz_end']
    print(t, '|', L[0][11:19], L[1][:14], '|', L[3][11:19], L[4][:14], '|', len(L), 'lines; matches:', [x.split()[0] for x in (L[2], L[5])],
          '| khz start', sorted(k0.values())[0] // 1000, '-', sorted(k0.values())[-1] // 1000, 'end', sorted(k1.values())[0] // 1000, '-', sorted(k1.values())[-1] // 1000, '| harness cpus used %.2f' % w['harness_cpus_used'])
