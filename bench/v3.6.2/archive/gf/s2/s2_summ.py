#!/usr/bin/env python3
"""s2_summ.py <run-dir>: GF-S2's tables from its cells and the reading of H1b by the rules of
plan.md (written before the cells ran).

The cells are GE's (bench/v3.6.2/archive/ge/cell.sh) and the tables are GF-S1's (s1_summ.py,
its first four sections, printed unchanged: a cell a row, the log's syncs, the A/A spread a
group, each arm against the group's A mean); its H1 to H3 readings are GF-S1's and are not
printed. `cells.txt` names each cell that ran: "<tag> <arm> <cores> <durability>", in the order
run; a tag's group is what stands before its last "-": `c1w` (the WAL writer's thread on CPU 1)
or `c1` (every thread on CPU 0).
Run from the archive: python3 -I s2_summ.py .   (s1_summ.py is found at ../s1/, gesumm.py at
../../ge/.)
"""
import contextlib, io, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
for p in (os.path.join(HERE, "..", "s1"), os.environ.get("GF_S1_ARCHIVE", "")):
    if p and os.path.exists(os.path.join(p, "s1_summ.py")):
        sys.path.insert(0, p)
        break
import s1_summ  # noqa: E402  (it puts gesumm.py's directory on the path)
from gesumm import load  # noqa: E402

NAME = {"c1w": "`c1w` (the writer on CPU 1)", "c1": "`c1` (every thread on CPU 0)"}


def n(v):
    return format(int(round(v)), ",")


def pct(x):
    return "%+.1f %%" % (x if abs(x) >= 0.05 else 0.0)


def void_reason(run, tag, arm, c):
    """plan.md's voids; None when the cell is a run of its arm. Stricter than the plan on one:
    any failed transaction voids, where the plan leaves scenario 5's own conflicts out (every
    cell of the pass read 0 failed, so the two agree here)."""
    d = run + "/" + tag
    why = []
    if c["failed"]:
        why.append("%d failed transactions" % c["failed"])
    ok, total = c["checks"].split(" of ")
    if ok != total:
        why.append("checks %s" % c["checks"])
    alive = open(d + "/stopcheck").read().strip().split("=")[1] if os.path.exists(d + "/stopcheck") else "?"
    if alive != "yes":
        why.append("server alive at return: %s" % alive)
    if tag.startswith("c1w-"):
        w = open(d + "/wcpu.txt").read() if os.path.exists(d + "/wcpu.txt") else ""
        if not re.search(r"new affinity list: 1\s*$", w, re.M):
            why.append("the writer's thread not shown placed on CPU 1")
    if arm == "arm":
        b = s1_summ.bodies(d)
        if b is None:
            why.append("no note of the bodies")
        elif b[1]:
            why.append("%d bodies built in the window" % b[1])
    return "; ".join(why) or None


def main():
    run = sys.argv[1].rstrip("/")
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        sys.argv = [sys.argv[0], run]
        s1_summ.main()
    print(buf.getvalue().split("\n### The readings")[0].rstrip())

    cells = [l.split() for l in open(run + "/cells.txt")]
    G = {}
    voids = []
    for tag, arm, _cores, _dur in cells:
        d = run + "/" + tag
        if not os.path.exists(d + "/out.json"):
            voids.append("%s (%s): no out.json" % (tag, arm))
            continue
        c = load(d)
        why = void_reason(run, tag, arm, c)
        if why:
            voids.append("%s (%s): %s" % (tag, arm, why))
            continue
        G.setdefault(tag.rsplit("-", 1)[0], {}).setdefault(arm, []).append((tag, c["tps"]))

    print("\n### The reading of H1b, by plan.md's rules\n")
    print("- **Voids** (read apart, not runs of their arm): %s." % ("; ".join(voids) if voids else "none"))
    P = [l.strip() for l in open(run + "/progress")]
    slow = [l for l in P if " SLOW " in l]
    probes = [(l.split("probe before ")[1].split(":")[0], int(l.split(": ")[-1].split()[0])) for l in P if "probe before " in l]
    low = ["%s (%s syncs in 6 s)" % (t, format(v, ",")) for t, v in probes if v < 33000]
    print("- **The probes**: %d before %d cells, the lowest %s and the highest %s syncs in 6 s. Under 33,000 and waited for (75 s, then probed again): %s. Cells run on a device that still read slow: %s." % (
        len(probes), len({t for t, _ in probes}), format(min(v for _, v in probes), ","), format(max(v for _, v in probes), ","),
        "; ".join(low) if low else "none", "; ".join(slow) if slow else "none"))
    R = {}
    for g in ("c1", "c1w"):
        A = [v for _, v in G.get(g, {}).get("A", [])]
        arm = [v for _, v in G.get(g, {}).get("arm", [])]
        if len(A) < 2 or not arm:
            print("- **%s**: not read - %d A runs, %d arm runs." % (NAME[g], len(A), len(arm)))
            R[g] = None
            continue
        lo, s = min(A), (max(A) - min(A)) / min(A)
        line = lo * (1 - s)
        under = [v < line for v in arm]
        R[g] = "all" if all(under) else ("none" if not any(under) else "mixed")
        mean_a, mean_arm = sum(A) / len(A), sum(arm) / len(arm)
        print("- **%s**: A %s tps (%d runs; lowest %s; A/A spread %.1f %%), so the line is %s tps. The arm %s tps (%d runs; %s under the line). The arm's mean against A's mean: %s; the arm's highest against A's lowest: %s." % (
            NAME[g], ", ".join(n(v) for v in A), len(A), n(lo), 100 * s, n(line), ", ".join(n(v) for v in arm), len(arm),
            {"all": "every run", "none": "no run", "mixed": "%d of %d runs" % (sum(under), len(under))}[R[g]],
            pct(100 * (mean_arm / mean_a - 1)), pct(100 * (max(arm) / lo - 1))))
    if R.get("c1") is None or R.get("c1w") is None:
        print("- **H1b: not determined** - a group is not there.")
        return
    control = {"all": "appears", "none": "does not appear", "mixed": "is mixed"}[R["c1"]]
    print("- **The control**: the arm's one-core fall %s in `c1`." % control)
    if R["c1w"] == "all":
        verdict = "refuted - with the writer on a CPU of its own in both arms every arm run is still under A's lowest run by more than the spread"
    elif R["c1"] == "all" and R["c1w"] == "none":
        verdict = "standing - the fall appears with every thread on CPU 0 and no arm run is under the line with the writer on CPU 1"
    else:
        verdict = "not determined - " + ("the control's fall %s" % control if R["c1"] != "all" else "the `c1w` arm runs are on both sides of the line")
    print("- **H1b by plan.md's rules: %s.** The order's clause read without the control (the arm under A's lowest `c1w` run by more than that group's spread) holds for %s." % (
        verdict, {"all": "every arm run", "none": "no arm run", "mixed": "some arm runs and not for others"}[R["c1w"]]))


if __name__ == "__main__":
    main()
