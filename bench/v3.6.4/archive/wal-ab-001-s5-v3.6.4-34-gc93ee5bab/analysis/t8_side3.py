"""One group's three arms second by second: the log write's mean, the tail segment's bytes in the page cache and whether its inode was a pool body.
Writes tables/persecond3.md (group r2c4: A first, B, W)."""
import sys, json
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from common import *

P = json.load(open(OUT + 'persecond.json'))
cells = ['r2c4-a1', 'r2c4-b', 'r2c4-w']
hdr = "| second | " + " | ".join("%s: log write, mean | tail, MiB in cache | tail taken | device reads" % t for t in cells) + " |"
L = [hdr, "|---|" + "---|" * (4 * len(cells))]
n = max(len(P[t]) for t in cells)
for i in range(n):
    row = ["%d" % (i + 1)]
    for t in cells:
        d = P[t][i]
        if d.get('tail') is None:
            row += ['-'] * 4
        else:
            row += [("%.1f µs%s" % (d['mean'], ' (slow)' if d['slow'] else '')) if d['n'] else 'no log write', "%d MiB (segment %s)" % (round(d['res'] / MIB), d['tail'].split('-')[2].split('.')[0]), 'yes' if d['taken'] else 'no', "%d reads" % d['reads']]
    L.append("| " + " | ".join(row) + " |")
open(OUT + 'persecond3.md', 'w').write('\n'.join(L) + '\n')
print('\n'.join(L[:6]))
