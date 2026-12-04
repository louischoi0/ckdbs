"""Shared loaders for S5's analysis. Every table is written to ./tables/ beside this file."""
import json, os, re, bisect

R = '/home/ukjin/bench-runs/wal-ab-001/s5/run/'
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = HERE + '/tables/'
os.makedirs(OUT, exist_ok=True)
CELLS = ("r1c4-a1 r1c4-b r1c4-w r1c4-a2 r1c8-a1 r1c8-b r1c8-w r1c8-a2 "
         "r2c4-a1 r2c4-w r2c4-b r2c4-a2 r2c8-a1 r2c8-w r2c8-b r2c8-a2").split()
GROUPS = ['r1c4', 'r1c8', 'r2c4', 'r2c8']
grp = lambda t: t.split('-')[0]
cores_of = lambda t: 4 if t[2:4] == 'c4' else 8
arm_of = lambda t: {'a': 'A', 'b': 'B', 'w': 'W'}[t.split('-')[1][0]]
fi = lambda x: format(int(round(x)), ',')
MIB = 1048576.0


def sp(s):
    return {(r[0], r[1]): r[2:] for r in s['spans']}


def load(tag):
    d = R + tag + '/'
    w = json.load(open(d + 'window.json'))
    o = json.load(open(d + 'out.json'))
    m = next(p for p in o['phases'] if p['name'] == 'mix')
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    return w, o, m, S


def side(tag):
    return [json.loads(l) for l in open(R + tag + '.side.jsonl')]


def dev(tag):
    return [json.loads(l) for l in open(R + tag + '.dev.jsonl')]


class Cell:
    def __init__(self, tag):
        self.tag = tag
        self.w, self.o, self.m, self.S = load(tag)
        self.T0, self.T1 = self.S[0]['t'], self.S[-1]['t']
        self.dt = self.T1 - self.T0
        self.ops = self.m['latency']['ops']
        self.wall = self.m['wall_s']
        self.wops = self.ops * self.dt / self.wall     # the window's operations, estimated
        self.arm = arm_of(tag)
        self.cores = cores_of(tag)

    def meta_delta(self, k):
        a, b = self.S[0]['meta'].get(k), self.S[-1]['meta'].get(k)
        return None if a is None or b is None else int(b) - int(a)

    def span_delta(self, name):
        """(count, total_us) of a span summed over cores between the window's first and last sample."""
        sa, sb = sp(self.S[0]), sp(self.S[-1])
        n = us = 0
        for (c, nm), v in sb.items():
            if c is not None and nm == name:
                u = sa.get((c, nm), [0, 0, 0])
                n += v[0] - u[0]
                us += v[1] - u[1]
        return n, us

    def wait_delta(self, ev):
        """sys.wait_stats delta for one event, per-core rows summed (the core-None row is a total and is left out)."""
        wa = {(x[0], x[1]): x[3] for x in self.S[0]['waits']}
        return sum(x[3] - wa.get((x[0], x[1]), 0) for x in self.S[-1]['waits'] if x[0] is not None and x[1] == ev)

    def seconds(self):
        """Per gc-sample second: dict(t0, t1, n flush_write, mean us, commits)."""
        rows = []
        prev = self.S[0]
        for s in self.S[1:]:
            a, b = sp(prev), sp(s)
            n = us = c = 0
            for (core, nm), v in b.items():
                if core is None:
                    continue
                u = a.get((core, nm), [0, 0, 0])
                if nm == 'flush_write':
                    n += v[0] - u[0]
                    us += v[1] - u[1]
                elif nm == 'commits':
                    c += v[0] - u[0]
            rows.append(dict(t0=prev['t'], t1=s['t'], n=n, mean=us / n if n else 0.0, commits=c))
            prev = s
        return rows


def interp(series, t):
    """Linear interpolation of a cumulative counter series [(t, v)]."""
    ts = [x[0] for x in series]
    i = bisect.bisect_left(ts, t)
    if i <= 0:
        return series[0][1]
    if i >= len(ts):
        return series[-1][1]
    (ta, va), (tb, vb) = series[i - 1], series[i]
    return va + (vb - va) * (t - ta) / (tb - ta) if tb > ta else va


def side_window(tag, c):
    """Side lines whose time is inside the window's first and last gc sample."""
    return [l for l in side(tag) if c.T0 <= l['t'] <= c.T1]
