"""User instructions an operation by symbol, two binaries: perf record over a cell."""
import argparse, os, subprocess, sys, time, collections, re
sys.path.insert(0, os.environ["TREE"] + "/tools")
import key_ab_001_close as ka
work, base = sys.argv[1], sys.argv[1] + "/keys-A"
cells, bins = sys.argv[2].split(","), sys.argv[3:]
args = argparse.Namespace(workdir=work, a=bins[0], b=bins[0], rows=200_000, sessions=16, cell_s=3.0)
got = collections.defaultdict(lambda: collections.defaultdict(float))
for b in bins:
    args.a = b
    with ka.server(args, "A", base, 1, 131072, ka.NO_CHECKPOINT) as s:
        for c in cells:
            t, kind = c.split(":")
            f = f"{work}/sym.data"
            q = subprocess.Popen(["perf", "record", "-q", "-e", "cpu_core/instructions/u", "-c", "1000003", "-p", str(s.proc.pid), "-o", f], stderr=subprocess.DEVNULL)
            time.sleep(0.2); row = ka.cell(s, t, kind, args); q.send_signal(2); q.wait()
            txt = subprocess.run(["perf", "report", "-i", f, "--stdio", "-g", "none", "-F", "sample,sym", "--percent-limit", "0"], capture_output=True, text=True).stdout
            n = row["tps"] * 3
            for line in txt.split("\n"):
                m = re.match(r"\s*(\d+)\s+\[.\]\s+(.*)", line)
                if m: got[c][(b, m[2].strip()[:110])] += int(m[1]) * 1000003 / n
for c in cells:
    a, b = bins
    syms = {k[1] for k in got[c]}
    print("\n", c, "total", *(round(sum(v for k, v in got[c].items() if k[0] == x)) for x in bins))
    for s in sorted(syms, key=lambda s: -abs(got[c][(b, s)] - got[c][(a, s)]))[:22]:
        print(f"  {got[c][(a, s)]:8.0f} {got[c][(b, s)]:8.0f} {got[c][(b, s)] - got[c][(a, s)]:+7.0f}  {s}")
