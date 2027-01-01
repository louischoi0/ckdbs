"""Instructions, cycles and misses an operation of the `keys` cells, by binary: what code placement does not move."""
import argparse, json, os, statistics, subprocess, sys, collections, time
sys.path.insert(0, os.environ["TREE"] + "/tools")
import key_ab_001_close as ka
p = argparse.ArgumentParser(); p.add_argument("--work"); p.add_argument("--rounds", type=int, default=3); p.add_argument("--cells"); p.add_argument("bins", nargs="+")
a = p.parse_args()
os.makedirs(a.work, exist_ok=True)
args = argparse.Namespace(workdir=a.work, a=a.bins[0], b=a.bins[0], rows=200_000, sessions=16, cell_s=1.0)
base = ka.make(args, "A", "keys", ka.key_tables(args))
EV = "instructions:u,cycles:u,branch-misses:u,L1-icache-load-misses:u,instructions:k,cycles:k"
got = collections.defaultdict(list)
for r in range(a.rounds):
    for b in a.bins if r % 2 == 0 else a.bins[::-1]:
        args.a = b
        with ka.server(args, "A", base, 1, 131072, ka.NO_CHECKPOINT) as s:
            for c in a.cells.split(","):
                t, kind = c.split(":")
                f = f"{a.work}/stat.txt"
                q = subprocess.Popen(["perf", "stat", "-x", ",", "-o", f, "-e", EV, "-p", str(s.proc.pid)])
                time.sleep(0.1)
                row = ka.cell(s, t, kind, args)
                q.send_signal(2); q.wait()
                n = row["tps"] * args.cell_s
                ev = {}
                for line in open(f):
                    w = line.split(",")
                    if len(w) > 3 and w[0].isdigit(): ev[w[2].replace("cpu_core/", "").replace("/", "")] = int(w[0]) / n
                got[c, os.path.basename(b)].append((row["tps"], ev))
for (c, b), rows in got.items():
    print(f"{c:12} {b:22} tps {statistics.median(x[0] for x in rows):9,.0f}  " + "  ".join(
        f"{k} {statistics.median(x[1].get(k, 0) for x in rows):,.1f}" for k in rows[0][1]))
