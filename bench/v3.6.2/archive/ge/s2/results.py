#!/usr/bin/env python3
"""results.py <out.md>: GE-S2's results file - results.tmpl.md's prose with each {{TABLE}} filled
from summary.md (summ.sh's output), both beside this script."""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
S = open(HERE + "/summary.md").read()

def sec(title, level="###"):
    """The table under a heading of summary.md, without the heading."""
    m = re.search(r"^%s %s[^\n]*\n(.*?)(?=^#{2,3} |\Z)" % (re.escape(level), re.escape(title)), S, re.M | re.S)
    assert m, title
    return m.group(1).strip()

def rows(table):
    L = [l for l in table.splitlines() if l.startswith("|")]
    return L[0], [[c.strip() for c in l.strip("|").split("|")] for l in L[2:]]

def waits():
    _, R = rows(sec("Waits (last run)", "##"))
    rate = {r[0]: r[1] for r in rows(sec("Latency and rate"))[1]}
    out = ["| cell | rate | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush`, `sched.run_queue`, `app.lock_wait` |", "|---|---|---|---|---|---|---|---|"]
    for r in R:
        n, late = re.match(r"(\d+) \((\d+)\)", r[2]).groups()
        ex = ", ".join("%s µs" % format(int(x), ",") for x in r[6].split(", "))
        out.append("| %s | %s | %s s | %s samples (%s late) | %s | %s | %s | %s |" % (r[0], rate[r[0]], r[1], format(int(n), ","), late, r[3], r[4], r[5], ex))
    return "\n".join(out)

def h3():
    _, R = rows(sec("H3's arithmetic", "##"))
    out = ["| cell | log syncs | `E[S]` | the formula, lower edge | spread evenly | upper edge | `w3_sync_wait` measured | the lower edge over the measurement |", "|---|---|---|---|---|---|---|---|"]
    f = lambda x: "%s µs" % format(int(x), ",")
    for r in R:
        if "floor" in r[0]:
            continue
        out.append("| %s | %s syncs | %s | %s | %s | %s | %s | %.1f times |" % (r[0], format(int(r[1]), ","), f(r[2]), f(r[3]), f(r[4]), f(r[5]), f(r[6]), int(r[3]) / int(r[6])))
    return "\n".join(out)

T = open(HERE + "/results.tmpl.md").read()
T = T.replace("{{WAITS}}", waits()).replace("{{H3}}", h3())
for key, (title, level) in {
    "LAT": ("Latency and rate", "###"), "SPAN": ("The wait by span", "###"), "DEVICE": ("The log's device and the data file's syncs", "###"),
    "REGIME": ("Each span's events and time by length", "###"), "H2": ("The long syncs, and H2", "###"),
    "BESIDE": ("Log syncs begun beside a data-file sync", "###"), "COVERED": ("What a sync covered", "###"),
    "WRITER": ("The writer's thread", "###"), "ROLLS": ("Rolls and the longest syncs", "##"),
    "CLASSES": ("The two spans a commit, by the class", "###"), "BOUNDS": ("The same split's bounds", "###"),
    "CLASSBESIDE": ("Log syncs of each class begun beside", "###"), "SECONDS": ("Second by second", "###"),
    "MICRO1": ("syncbench: the first pass", "##"), "MICROX": ("syncbench: the pass of x/", "##"), "MICRODEV": ("syncbench: the pass of dev/", "##"),
    "BODY": ("syncbench: a segment body built", "##"), "DEVSUMM": ("The device's own counters", "##")}.items():
    T = T.replace("{{%s}}" % key, sec(title, level))
assert "{{" not in T, re.findall(r"\{\{\w+\}\}", T)
open(sys.argv[1], "w").write(T)
print(len(T.splitlines()), "lines")
