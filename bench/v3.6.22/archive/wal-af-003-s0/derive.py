#!/usr/bin/env python3
"""WAL-AF-003-S0: re-derive the work order's section 1.2 [computed] rows from a rep's raw files.

Usage: derive.py <rep dir> [<rep dir> ...]
A rep dir holds collect.json (or collect.json.gz) and engine.log, as the perf archive's
harness writes them (cases/<ID>/r<N>/raw/<n>/, or ~/bench-runs/dpa/runs/<run>/<case>/rep<n>/).

Sources: sys.commit_wait_spans and sys.commit_wait_span_histogram instance rows (core NULL),
window differences (engine_end minus engine_start); sys.checkpoints rows new in the window;
the engine log's '[checkpoint] run:' lines with pages > 0 stamped inside the window, less the
first (which may have started before it): 39 of 40 at 600 s. Section 1.2 as first written took
the log's last 39, which at the archive reps included the two runs after the window.
"""
import gzip, json, os, re, sys

PAGE = 8192


def load(rep):
    p = os.path.join(rep, "collect.json")
    if os.path.exists(p):
        return json.load(open(p))
    return json.load(gzip.open(p + ".gz"))


def spans(snap):
    return {r[1]: r for r in (snap or {}).get("commit_wait_spans") or [] if r[0] is None}


def span(c, name):
    s, e = spans(c["engine_start"]), spans(c["engine_end"])
    if name not in e:
        return 0, 0
    b = s.get(name, [None, name, 0, 0, 0])
    return (e[name][2] or 0) - (b[2] or 0), (e[name][3] or 0) - (b[3] or 0)


def hist(c, name):
    key = lambda r: (r[1], r[2])
    s = {key(r): r for r in c["engine_start"].get("commit_wait_span_histogram") or [] if r[0] is None}
    out = []
    for r in c["engine_end"].get("commit_wait_span_histogram") or []:
        if r[0] is not None or r[1] != name:
            continue
        b = s.get(key(r), [None, name, r[2], r[3], 0, 0])
        n = (r[4] or 0) - (b[4] or 0)
        nb = (r[5] or 0) - (b[5] or 0)
        if n:
            out.append((r[3], n, nb / PAGE / n))
    return out


def ckpt_rows(c):
    k = lambda r: (r[0], r[1])
    s = {k(r) for r in c["engine_start"].get("checkpoints") or []}
    return [r for r in c["engine_end"].get("checkpoints") or [] if k(r) not in s]


RUN = re.compile(r"\[checkpoint\] run: (.*)")


def run_lines(rep, w0, w1):
    """Run lines with pages > 0 logged inside the window [w0, w1] (unix s, the line's leading stamp).
    The log also holds the dataset build's runs before it and the post-window runs after it."""
    out = []
    for line in open(os.path.join(rep, "engine.log"), errors="replace"):
        m = RUN.search(line)
        if m and w0 <= int(line.split(None, 1)[0]) <= w1:
            out.append({k: int(v) for k, v in re.findall(r"(\w+)=(-?\d+)", m.group(1))})
    return [r for r in out if r.get("pages", 0) > 0]


def derive(rep):
    c = load(rep)
    w0, w1 = (t / 1e9 for t in c["window_ns"])  # [start, end] in unix ns
    win_s = w1 - w0
    ds_n, ds_us = span(c, "device_sync")
    db_n, db_us = span(c, "device_sync_beside_data")
    dd_n, dd_us = span(c, "data_sync")
    commits, _ = span(c, "commits")
    _, w3 = span(c, "w3_sync_wait")
    _, w4 = span(c, "w4_sync")
    rows = ckpt_rows(c)
    ck_pages = sum(r[3] for r in rows)
    runs = len(rows)
    take = run_lines(rep, w0, w1)[1:]  # the first may have started before the window
    n = max(len(take), 1)
    mean = lambda k: sum(r.get(k, 0) for r in take) / n
    in_wall = sum(r.get("wall_us", 0) for r in take) / 1e6
    in_commits = sum(r.get("commits", 0) for r in take)
    in_sync = sum(r.get("commit_sync_us", 0) for r in take)
    out_wall = win_s - in_wall
    out_commits = commits - in_commits
    d = {
        "rep": rep,
        "window_s": round(win_s, 1),
        "log_syncs": ds_n,
        "log_sync_us": round(ds_us / ds_n) if ds_n else None,
        "log_sync_not_beside_us": round((ds_us - db_us) / (ds_n - db_n)) if ds_n > db_n else None,
        "beside_count": db_n,
        "beside_us": round(db_us / db_n) if db_n else None,
        "data_syncs": dd_n,
        "data_sync_ms": round(dd_us / dd_n / 1000, 2) if dd_n else None,
        "commits_a_log_sync": round(commits / ds_n, 2) if ds_n else None,
        "log_sync_s_total": round(ds_us / 1e6, 1),
        "checkpoint_rows": runs,
        "checkpoint_pages": ck_pages,
        "pages_a_data_sync": round(ck_pages / dd_n) if dd_n else None,
        "run_lines_read": len(take),
        "run_wall_s": round(mean("wall_us") / 1e6, 2),
        "run_steps": round(mean("steps")),
        "run_pages": round(mean("pages")),
        "run_data_syncs": round(dd_n / runs) if runs else None,
        "run_log_park_ms": round(mean("log_park_us") / 1000),
        "run_data_sync_inflight_s": round(dd_us / runs / 1e6, 2) if runs else None,
        "inside_commits_s": round(in_commits / in_wall) if in_wall else None,
        "inside_w34_us": round(in_sync / in_commits) if in_commits else None,
        "outside_commits_s": round(out_commits / out_wall) if out_wall > 0 else None,
        "outside_w34_us": round((w3 + w4 - in_sync) / out_commits) if out_commits > 0 else None,
        "data_sync_hist": [(lo, n_, round(p)) for lo, n_, p in hist(c, "data_sync")],
    }
    if d["run_data_sync_inflight_s"] and d["run_wall_s"]:
        d["run_inflight_share"] = round(d["run_data_sync_inflight_s"] / d["run_wall_s"], 2)
    return d


if __name__ == "__main__":
    for rep in sys.argv[1:]:
        print(json.dumps(derive(rep)))
