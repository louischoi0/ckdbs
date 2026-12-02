#!/usr/bin/env python3
"""results.py <out.md>: GE-S3's results file - results.tmpl.md's prose with each {{TABLE}} filled
from summary.md (summ.sh's output), both beside this script."""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
S = open(HERE + "/summary.md").read()


def sec(title, level="###"):
    """The body under a heading of summary.md, without the heading."""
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


def w3_rows():
    """The spans-by-length table, its `w3_sync_wait` rows alone (the rows the prose reads)."""
    L = [l for l in sec("Each span's events and time by length").splitlines() if l.startswith("|")]
    return "\n".join(L[:2] + [l for l in L[2:] if "`w3_sync_wait`" in l])


T = open(HERE + "/results.tmpl.md").read()
T = T.replace("{{WAITS}}", waits()).replace("{{REGIME}}", w3_rows())
for key, (title, level) in {
    "RUNS": ("A run a row", "###"), "READING": ("The reading, by the rule", "###"), "BESIDE": ("Beside the bar, no bar", "###"),
    "RUNS1": ("First pass: A run a row", "###"), "READING1": ("First pass: The reading, by the rule", "###"),
    "LAT": ("Latency and rate", "###"), "SPAN": ("The wait by span", "###"),
    "DEVICE": ("The log's device and the data file's syncs", "###"),
    "CLASSES": ("The two spans a commit, by the class", "###"), "BOUNDS": ("The same split's bounds", "###"),
    "SECONDS": ("Second by second", "###"), "ONECORE": ("One core (onecore.py)", "##"),
    "DEVSUMM": ("The device's own counters", "##"), "DEVSUMM1": ("The first pass: the device's own counters", "##"),
    "PROBE": ("The device's state by the lone syncer", "##")}.items():
    T = T.replace("{{%s}}" % key, sec(title, level))
assert "{{" not in T, re.findall(r"\{\{\w+\}\}", T)
open(sys.argv[1], "w").write(T)
print(len(T.splitlines()), "lines")
