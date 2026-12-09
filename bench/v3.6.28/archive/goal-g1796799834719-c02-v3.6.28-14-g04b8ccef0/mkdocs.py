#!/usr/bin/env python3
"""Writes goal run G1796799834719's second results file and its Submission from the cells on disk.
usage: mkdocs.py <worktree> <head-short-sha> <time-utc>   (run again when another decisive cell ends)"""
import json, re, statistics as st, subprocess, sys
from pathlib import Path
R = Path.home() / "bench-runs/g1796799834719"
W = Path(sys.argv[1]); HEAD = sys.argv[2]; NOW = sys.argv[3]
TX = ("new_order", "payment", "order_status", "delivery", "stock_level")
NAME = {"new_order": "NewOrder", "payment": "Payment", "order_status": "OrderStatus", "delivery": "Delivery", "stock_level": "StockLevel"}

def cell(d):
    d = Path(d)
    try:
        dr = json.load(open(d / "driver.json")); c = json.load(open(d / "collect.json")); ck = json.load(open(d / "checks.json"))
    except Exception:
        return None
    win = (dr["window"]["end_unix_ns"] - dr["window"]["start_unix_ns"]) / 1e9
    tot = sum(v["commits"] for v in dr["tx"].values()); ab = dr.get("aborts", {}); failed = dr.get("failed", 0)
    per = lambda n: n / tot * 1e4
    rt = sum(1 for t in dr["tx"].values() if t.get("rt90_ok") is False)
    f = max(0, 1 - 0.02 * per(failed)) * max(0, 1 - 0.01 * per(ab.get("deadlock", 0))) * max(0, 1 - 0.002 * per(ab.get("serialization", 0) + ab.get("lock_timeout", 0) + ab.get("other", 0))) * max(0, 1 - 0.10 * rt)
    a = c["os_start"]["disk"]; b = c["os_end"]["disk"]
    wr = (b["write_sectors"] - a["write_sectors"]) * 512
    items = ck if isinstance(ck, list) else ck.get("consistency", ck.get("checks", []))
    return dict(tps=tot / win, score=tot / win * f, tot=tot, win=win, kb=wr / 1024 / tot, mibs=wr / 1048576 / win,
                checks=all((x.get("ok") if isinstance(x, dict) else bool(x)) for x in items) if items else False,
                ser=ab.get("serialization", 0), dead=ab.get("deadlock", 0), failed=failed, rt=rt,
                p={t: dr["tx"][t] for t in TX if t in dr["tx"]}, dir=str(d))

# the decisive cells: one harness run a cell, in the order decisive.sh ran them
dec = []
log = (R / "decisive.log").read_text() if (R / "decisive.log").exists() else ""
runs = re.findall(r"run (\d{8}-\d{6}): 1 cases", log)
count = {"pg": 0, "kds": 0}
for run in runs:
    for cdir in sorted((R / "dpa-runs" / run).glob("DBC02-*")):
        side = "pg" if "PGS" in cdir.name else "kds"
        c = cell(cdir / "rep1")
        if c:
            count[side] += 1
            c["label"] = f"d-{side}-{count[side]}"; c["side"] = side; dec.append(c)
notrun = re.findall(r"CELL (\d) (\S+) NOT STARTED", log)
done = "DECISIVE DONE" in log
pg = [c for c in dec if c["side"] == "pg"]; kds = [c for c in dec if c["side"] == "kds"]
SM = R / "dpa-runs/20261209-042619-smoke"
sa = cell(SM / "DBC02-KDS-v3.6.28-SA/rep1"); sd = cell(SM / "DBC02-KDS-v3.6.28-SD/rep1")
n = lambda x: f"{x:,.0f}"
def tabs(pairs):
    return subprocess.run([sys.executable, "-I", "/tmp/claude-1000/dpatab.py"] + [f"{l}={d}" for l, d in pairs], capture_output=True, text=True, cwd=R).stdout.strip()

if pg and kds:
    mp = st.mean(c["score"] for c in pg); mk = st.mean(c["score"] for c in kds); ratio = mk / mp
    reps = f"{len(kds)} KDS and {len(pg)} PostgreSQL"
    cvk = 100 * st.pstdev([c["tps"] for c in kds]) / st.mean(c["tps"] for c in kds) if len(kds) > 1 else None
    cvp = 100 * st.pstdev([c["tps"] for c in pg]) / st.mean(c["tps"] for c in pg) if len(pg) > 1 else None
    spread = (f"The two reps of a side differ by {abs(kds[0]['tps'] - kds[1]['tps']) / mk * 100:.1f} % (KDS)" if len(kds) > 1 else "KDS has one rep") + \
             (f" and {abs(pg[0]['tps'] - pg[1]['tps']) / mp * 100:.1f} % (PostgreSQL)" if len(pg) > 1 else " and PostgreSQL has one rep")
    lo = min(c["score"] for c in kds) / max(c["score"] for c in pg); hi = max(c["score"] for c in kds) / min(c["score"] for c in pg)
    head = (f"**{ratio:.2f}** (KDS {' / '.join(n(c['score']) for c in kds)} against PostgreSQL {' / '.join(n(c['score']) for c in pg)}, "
            f"rep scores; means {n(mk)} and {n(mp)}; the lowest KDS rep over the highest PostgreSQL rep is {lo:.2f}, the highest over the lowest {hi:.2f})")
    state = "complete as ordered (PG KDS PG KDS)" if len(dec) == 4 else f"**{len(dec)} of 4 cells**" + (" - the batch is still running as this is written" if not done else " - the rest were not started: they could not end before the Submission's time")
else:
    ratio = None; head = "**not measured** (no decisive pair has ended)"; reps = "0"; state = "no cell ended"; spread = ""; mp = mk = 0
q = lambda cs, t, k, fmt: " / ".join(format(c["p"][t][k], fmt) for c in cs)
tail = ""
if pg and kds:
    tail = "\n".join(f"| {NAME[t]} | {q(kds, t, 'p50_ms', '.1f')} | {q(pg, t, 'p50_ms', '.1f')} | {q(kds, t, 'p99_ms', '.0f')} | {q(pg, t, 'p99_ms', '.0f')} | {q(kds, t, 'p999_ms', '.0f')} | {q(pg, t, 'p999_ms', '.0f')} |" for t in TX)
dectab = tabs([(c["label"], c["dir"]) for c in dec]) if dec else "(no cell ended)"
scrtab = tabs([("sa-1", sa["dir"]), ("sd-1", sd["dir"])])
goal = "The goal's 2.0 is not reached." if ratio is not None else "The goal's ratio is not measured."
rows = "\n".join(f"| `{c['label']}` | {'PostgreSQL 17.12, `PGS-17.12-AD`' if c['side'] == 'pg' else 'KDS, `SD`'} | {n(c['tps'])} | {n(c['score'])} | {c['kb']:.1f} | {c['mibs']:.1f} | {c['ser']} | {c['dead']} | {c['failed']} | {str(c['checks']).lower()} |" for c in dec)
ctx = dict(HEAD=HEAD, NOW=NOW, head=head, reps=reps, state=state, spread=spread, goal=goal, tail=tail, dectab=dectab, scrtab=scrtab, rows=rows,
           sa=n(sa["tps"]), sd=n(sd["tps"]), sdpct=f"{(sd['tps'] / sa['tps'] - 1) * 100:.1f}", sakb=f"{sa['kb']:.1f}", sdkb=f"{sd['kb']:.1f}",
           ratio=f"{ratio:.2f}" if ratio else "not measured", mk=n(mk), mp=n(mp),
           notrun="; ".join(f"cell {i} ({c}) was not started: it could not end by 10:50 UTC" for i, c in notrun) or ("every cell that was ordered ran" if done else "the batch is still running as this is written"))
def fill(t):
    for k, v in ctx.items():
        t = t.replace("@@" + k + "@@", str(v))
    left = re.findall(r"@@\w+@@", t)
    assert not left, left
    return t
RES = W / "bench/v3.6.28/results-goal-g1796799834719-c02-stock-v3.6.28-14-g04b8ccef0.md"
RES.write_text(fill((R / "results.tmpl.md").read_text()))
SUB = W / "docs/goal-runs/G1796799834719.md"
SUB.write_text(fill((R / "submission.tmpl.md").read_text()))
print("ratio", ctx["ratio"], "| cells", [(c["label"], round(c["tps"]), round(c["score"]), round(c["kb"], 1), c["checks"]) for c in dec], "| state", state)
