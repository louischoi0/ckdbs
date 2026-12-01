#!/usr/bin/env python3
"""threadcpu.py <conf-substring> <status.cell> <out.json>: per-thread CPU ticks at mix start+3 and mix start+38."""
import os, sys, time, json, subprocess
sub, sc, out = sys.argv[1:4]
def pid():
    for p in os.listdir("/proc"):
        if p.isdigit():
            try:
                c = open(f"/proc/{p}/cmdline").read()
            except Exception: continue
            if "kds_server" in c and sub in c: return int(p)
def snap(p):
    r = {}
    for t in os.listdir(f"/proc/{p}/task"):
        try:
            s = open(f"/proc/{p}/task/{t}/stat").read()
            comm = s[s.index("(")+1:s.rindex(")")]; f = s[s.rindex(")")+2:].split()
            r[t] = (comm, int(f[11]), int(f[12]))
        except Exception: pass
    return r
while True:
    p = pid()
    if p: break
    time.sleep(1)
ms = None
while ms is None:
    try:
        l = open(sc).read().split()
        if l[2:3] == ["mix"]: ms = int(l[0])
    except Exception: pass
    time.sleep(0.5)
while time.time() < ms + 3: time.sleep(0.2)
a = snap(p); t0 = time.time()
while time.time() < ms + 38: time.sleep(0.2)
b = snap(p); dt = time.time() - t0
res = {}
for t, (c, u, s) in b.items():
    if t in a:
        res.setdefault(c, [0, 0, 0]); res[c][0] += u - a[t][1]; res[c][1] += s - a[t][2]; res[c][2] += 1
tck = os.sysconf("SC_CLK_TCK")
json.dump({"dt": dt, "threads": {c: {"user_s": v[0]/tck, "sys_s": v[1]/tck, "n": v[2]} for c, v in res.items()}}, open(out, "w"), indent=1)
