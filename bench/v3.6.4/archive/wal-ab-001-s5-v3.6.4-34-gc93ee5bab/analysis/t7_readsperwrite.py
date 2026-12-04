"""In the slow seconds of each B cell: device reads against log writes, and the device's read time against the log write's. Writes tables/readsperwrite.md"""
import sys, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

P = json.load(open(OUT + 'persecond.json'))
L = ["| cell | slow seconds | log writes in them | device reads in them | reads per log write | MiB read in them | a read, mean (device time, `/proc/diskstats`) | a log write, mean in them | other seconds: reads per log write |", "|---|---|---|---|---|---|---|---|---|"]
for t in CELLS:
    if arm_of(t) != 'B':
        continue
    c = Cell(t)
    S = side(t)
    rd = [(l['t'], l['disk'][0]) for l in S]; ms = [(l['t'], l['disk'][2]) for l in S]
    rows = c.seconds()
    sl = [(r, d) for r, d in zip(rows, P[t]) if d['n'] > 0 and d['mean'] > 10.0]
    ot = [(r, d) for r, d in zip(rows, P[t]) if d['n'] > 0 and d['mean'] <= 10.0]
    n = sum(d['n'] for _, d in sl); r_ = sum(d['reads'] for _, d in sl); sec = sum(d['sect'] for _, d in sl)
    rms = sum(interp(ms, r['t1']) - interp(ms, r['t0']) for r, _ in sl)
    mean = sum(d['n'] * d['mean'] for _, d in sl) / n
    no = sum(d['n'] for _, d in ot); ro = sum(d['reads'] for _, d in ot)
    L.append("| %s | %d s | %s | %s | %.2f | %.1f MiB | %s µs | %.1f µs | %.3f |" % (t, len(sl), fi(n), fi(r_), r_ / n, sec * 512 / MIB, fi(1000.0 * rms / r_), mean, ro / no))
open(OUT + 'readsperwrite.md', 'w').write('\n'.join(L) + '\n')
print('\n'.join(L))
