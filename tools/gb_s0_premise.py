#!/usr/bin/env python3
"""GB-S0's premise (workorder-gb-template-read-modify-write.md §5, GB-S0).

Per business body of `tools/gb_bodies.py` (the ledger transfer, the stock
trade, the order entry's head), in both forms the engine runs today:

  explicit  BEGIN, the statements prepared by name and bound with typed
            parameters, the client's own checks between them, COMMIT
            (`kwp.Connection`: one frame group a statement, one round trip each);
  today     one `CALL` of the lossy template `CREATE TEMPLATE` admits today.

The server is a build with the spike's counters
(`bench/v3.5.3/archive/gb-s0-premise-*/spike/`, never committed to the
engine) or the same commit unpatched. One fresh server a round and arm; the
tables are preloaded with 20,000 rows each; keys are drawn uniformly from a
seeded generator. Every cell measures the server process's on-CPU time per
transaction (every thread, `/proc/<pid>/task/*/schedstat`) and the client's
per-transaction latency; with the spike, the server's own per-statement parts
(parse, bind, compile, descent, claim, write, commit) come back at the
server's exit.

    run     tools/gb_s0_premise.py run --bin <server copy> --run-dir <dir> --out <dir> --rounds R
    probe   tools/gb_s0_premise.py probe --bin <server copy> --run-dir <dir>
    report  tools/gb_s0_premise.py report --out <dir> [--out <dir2>]

`run` plays each round as two arms of the same binary (A, B) in alternating
order, a fresh server and data file each, and writes `arm-<round>-<A|B>.json`
under `--out`; an existing file is skipped, so a run is resumed by running
it again. The last arm collects its waits through ASH (`ash_interval_ms =
100`, bench/README.md). The server is pinned to `--server-cpus`, this driver
to `--client-cpus`.
"""

import argparse
import glob
import json
import os
import random
import re
import shutil
import statistics
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gb_bodies  # noqa: E402
import kwp  # noqa: E402

ROWS = 20000
WARM = 300
SCALE = 2
DEC_MOD = (18 << 8) | SCALE  # a decimal parameter's type_mod: the scale is its low byte
BODY_NAMES = ["transfer", "trade", "order"]
CELLS = [(b, f) for b in BODY_NAMES for f in ("explicit", "today")]
BODY_OF = {"transfer": gb_bodies.TRANSFER, "trade": gb_bodies.TRADE, "order": gb_bodies.ORDER_ENTRY}


# ---- server ---------------------------------------------------------------

def cpu_s(pid):
    total = 0
    for tid in os.listdir(f"/proc/{pid}/task"):
        try:
            with open(f"/proc/{pid}/task/{tid}/schedstat") as f:
                total += int(f.read().split()[0])
        except (FileNotFoundError, ProcessLookupError):
            pass
    return total / 1e9


def host_state():
    with open("/proc/loadavg") as f:
        load = f.read().strip()
    comp = subprocess.run(["pgrep", "-c", "cc1plus"], capture_output=True, text=True).stdout.strip()
    return {"loadavg": load, "cc1plus": int(comp or 0)}


def start(binpath, run_dir, port, spike_out, server_cpus, ash):
    shutil.rmtree(run_dir, ignore_errors=True)
    os.makedirs(run_dir)
    conf = os.path.join(run_dir, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {run_dir}/d.db\nport = {port}\ncores = 1\n"
                f"durability = relaxed\nbuffer_pool_frames = 65536\n"
                f"log_file = s.log\nlog_dir = {run_dir}\nlog_level = warn\n")
        if ash:
            f.write("ash_interval_ms = 100\n")
    env = dict(os.environ)
    if spike_out:
        env["GB_SPIKE_OUT"] = spike_out
    pin = ["taskset", "-c", server_cpus] if server_cpus else []
    proc = subprocess.Popen(pin + [binpath, "--config", conf],
                            stdout=open(os.path.join(run_dir, "s.stderr"), "w"),
                            stderr=subprocess.STDOUT, env=env)
    deadline = time.time() + 120
    while True:
        try:
            return proc, kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                raise SystemExit(f"server did not listen; see {run_dir}/s.stderr")
            time.sleep(0.05)


def run_sql(c, sql):
    try:
        return c.execute(sql)
    except kwp.KwpError as e:
        raise SystemExit(f"{sql[:140]}: {e.as_reply_line()}")


def multi_insert(c, table, rows):
    for lo in range(0, len(rows), 500):
        run_sql(c, f"INSERT INTO {table} VALUES " + ", ".join(rows[lo:lo + 500]))


def load(c):
    for ddl in gb_bodies.SCHEMA:
        run_sql(c, ddl)
    multi_insert(c, "gb_accounts", [f"({i}, {i % 997}, 100000.00)" for i in range(1, ROWS + 1)])
    multi_insert(c, "gb_positions", [f"({i}, {i}, 1000000000, 1000000, 0, 20000)" for i in range(1, ROWS + 1)])
    multi_insert(c, "gb_districts", [f"({i}, {i % 50}, 'd{i % 1000}', 7, 0, 1)" for i in range(1, ROWS + 1)])
    multi_insert(c, "gb_stock", [f"({i}, {i % 50}, {i}, 1000000, 0, 0, 0, 'info')" for i in range(1, ROWS + 1)])
    for b in BODY_NAMES:
        run_sql(c, BODY_OF[b]["today"])


# ---- the bodies' parameters and runners ---------------------------------------

def i64(v):
    return (kwp.T_INT64, 0, struct.pack("<q", v))


def dec(cents):
    return (kwp.T_DECIMAL, DEC_MOD, struct.pack("<q", cents))


def money(cents):
    return f"{cents // 100}.{cents % 100:02d}"


def draws(body, n, seed):
    """The n transactions' parameters of a body, drawn before the clock starts."""
    r = random.Random(seed)
    out = []
    for _ in range(n):
        if body == "transfer":
            src = r.randint(1, ROWS)
            dst = r.randint(1, ROWS - 1)
            dst = dst if dst < src else dst + 1
            out.append((src, dst, r.randint(1, 5000)))
        elif body == "trade":
            buyer = r.randint(1, ROWS)
            seller = r.randint(1, ROWS - 1)
            seller = seller if seller < buyer else seller + 1
            out.append((buyer, seller, r.randint(1, 500), r.randint(1, 5), r.randint(1, 100)))
        else:
            out.append((r.randint(1, ROWS), r.randint(1, ROWS), r.randint(1, ROWS), r.randint(1, 5)))
    return out


class Runner:
    """One body in both forms over one connection. `frames` counts what this
    client sends: one write (round trip) per BEGIN, statement and COMMIT."""

    def __init__(self, c):
        self.c = c
        self.next_o = {}  # the order entry's district counters, for the `today` form
        self.now = 1700000000
        for b in BODY_NAMES:
            for i, (sql, _args, _what) in enumerate(BODY_OF[b]["explicit"]):
                c.prepare(f"{b}{i}", sql)
        self.round_trips = 0

    def explicit(self, body, p):
        c = self.c
        ex = c.execute
        c.begin()
        if body == "transfer":
            src, dst, amt = p
            _, rows, _, _ = ex(None, [i64(src)], statement="transfer0")
            if int.from_bytes(rows[0][0], "little", signed=True) < amt:
                c.rollback()
                return False
            _, rows, _, _ = ex(None, [dec(amt), i64(src)], statement="transfer1")
            src_after = rows[0][0]
            _, rows, _, _ = ex(None, [dec(amt), i64(dst)], statement="transfer2")
            dst_after = rows[0][0]
            ex(None, [i64(src), dec(amt), (kwp.T_DECIMAL, DEC_MOD, src_after)], statement="transfer3")
            ex(None, [i64(dst), dec(amt), (kwp.T_DECIMAL, DEC_MOD, dst_after)], statement="transfer4")
        elif body == "trade":
            buyer, seller, asset, qty, price = p
            _, rows, _, _ = ex(None, [i64(qty), i64(price), i64(qty), i64(buyer)], statement="trade0")
            buyer_after = rows[0][0]
            if int.from_bytes(buyer_after, "little", signed=True) < 0:
                c.rollback()
                return False
            _, rows, _, _ = ex(None, [i64(qty), i64(price), i64(qty), i64(seller)], statement="trade1")
            seller_after, seller_qty = rows[0][0], rows[0][1]
            if int.from_bytes(seller_qty, "little", signed=True) < 0:
                c.rollback()
                return False
            ex(None, [i64(buyer), i64(asset), i64(qty), i64(price), (kwp.T_INT64, 0, buyer_after)],
               statement="trade2")
            ex(None, [i64(seller), i64(asset), i64(qty), i64(price), (kwp.T_INT64, 0, seller_after)],
               statement="trade3")
        else:
            d, cust, s, qty = p
            _, rows, _, _ = ex(None, [i64(d)], statement="order0")
            nxt = int.from_bytes(rows[0][0], "little", signed=True)
            self.next_o[d] = nxt + 1  # the `today` form's counter follows the row's
            self.now += 1
            ex(None, [i64(d * 10000000 + nxt - 1), i64(d), i64(nxt - 1), i64(cust), i64(self.now)],
               statement="order1")
            _, rows, _, _ = ex(None, [i64(qty), i64(qty), i64(s)], statement="order2")
            if int.from_bytes(rows[0][0], "little", signed=True) < 0:
                c.rollback()
                return False
        c.commit()
        return True

    def today(self, body, p):
        if body == "transfer":
            src, dst, amt = p
            sql = f"CALL gb_transfer_today({src}, {dst}, {money(amt)}, 99999.00, 100001.00)"
        elif body == "trade":
            buyer, seller, asset, qty, price = p
            sql = f"CALL gb_trade_today({buyer}, {seller}, {asset}, {qty}, {price}, 999999000, 1000001000)"
        else:
            d, cust, s, qty = p
            nxt = self.next_o.get(d, 2)  # d_next_o_id starts at 1: the first RETURNING value is 2
            self.next_o[d] = nxt + 1
            self.now += 1
            sql = f"CALL gb_order_entry_today({d}, {cust}, {s}, {qty}, {self.now}, {nxt})"
        self.c.execute(sql)
        return True


class CountingSock:
    """Wraps a socket: counts the client's writes (a write is a round trip's
    request) and bytes. Used by `probe` only, so no timed arm pays for it."""

    def __init__(self, sock):
        self._sock = sock
        self.writes = 0
        self.bytes = 0

    def sendall(self, data):
        self.writes += 1
        self.bytes += len(data)
        return self._sock.sendall(data)

    def __getattr__(self, name):
        return getattr(self._sock, name)


def phase(c, name):
    try:
        c.execute(f"SELECT * FROM gb_phase_{name}")
    except kwp.KwpError:
        pass  # the engine refuses it; the spike read the name first


def pct(xs):
    xs = sorted(xs)
    n = len(xs)
    at = lambda q: xs[min(n - 1, int(q * n))]
    return {"n": n, "p0": xs[0], "p25": at(0.25), "p50": at(0.50), "p95": at(0.95), "p99": at(0.99),
            "mean": sum(xs) / n}


# ---- ASH ---------------------------------------------------------------------

def num(x):
    if x is None:
        return None
    return int.from_bytes(x, "little", signed=True) if len(x) == 8 else int(x.decode())


def wait_stats(c):
    _, rows, _, _ = c.execute("SELECT core, event, count, total_us FROM sys.wait_stats")
    tot = {}
    for r in rows:
        ev = (r[1] or b"").decode()
        a = tot.get(ev, (0, 0))
        tot[ev] = (a[0] + (num(r[2]) or 0), a[1] + (num(r[3]) or 0))
    return tot


def ash_read(c):
    _, rows, _, _ = c.execute("SELECT sample_ts_us, core, state, event, class, late FROM sys.ash")
    g, instants = {}, set()
    for r in rows:
        k = ((r[2] or b"").decode(), (r[3] or b"").decode(), (r[4] or b"").decode())
        a = g.setdefault(k, [0, 0])
        a[0] += 1
        a[1] += num(r[5]) or 0
        instants.add(num(r[0]))
    _, meta, _, _ = c.execute("SELECT * FROM sys.meta")
    return {"samples": len(rows), "instants": len(instants),
            "groups": sorted(([*k, *v] for k, v in g.items()), key=lambda x: -x[3]),
            "meta": {(r[1] or b"").decode(): (r[2] or b"").decode() for r in meta
                     if (r[0] or b"") == b"ash"}}


# ---- one arm ----------------------------------------------------------------------

def parse_spike(path):
    spike, cal = {}, {}
    with open(path) as f:
        for line in f:
            f4 = line.rstrip("\n").split("\t")
            if len(f4) != 4:
                continue  # a slot key that carried a newline: its parts are not read
            slot, part, v, n = f4
            if slot == "__cal":
                cal[part] = float(v)
            else:
                spike.setdefault(slot, {})[part] = [float(v), int(n)]
    return spike, cal


def run_arm(args, tag, order_rev, ash, seed):
    run_dir = os.path.join(args.run_dir, "srv")
    spike_out = os.path.join(args.run_dir, f"spike-{tag}.txt") if args.spike else None
    host_before = host_state()
    proc, c = start(args.bin, run_dir, args.port, spike_out, args.server_cpus, ash)
    cells = {}
    verify = {}
    waits = None
    try:
        load(c)
        run = Runner(c)
        cells_order = list(CELLS)
        if order_rev:
            cells_order.reverse()
        counts = {b: 0 for b in BODY_NAMES}
        if ash:
            wait0 = wait_stats(c)
        for body, form in cells_order:
            fn = run.explicit if form == "explicit" else run.today
            phase(c, "warm")
            for p in draws(body, WARM, seed + 1):
                fn(body, p)
            counts[body] += WARM
            ps = draws(body, args.n, seed + 2)
            phase(c, f"{body}_{form}")
            lat = []
            pc = time.perf_counter
            before = cpu_s(proc.pid)
            t0 = pc()
            for p in ps:
                a = pc()
                if not fn(body, p):
                    raise SystemExit(f"{body} {form}: a transaction rolled back")
                lat.append((pc() - a) * 1e6)
            wall = pc() - t0
            cpu = cpu_s(proc.pid) - before
            counts[body] += args.n
            cells[f"{body}_{form}"] = {"process_cpu_us_per_txn": cpu / args.n * 1e6,
                                       "client_wall_us_per_txn": wall / args.n * 1e6,
                                       "latency_us": pct(lat),
                                       "round_trips_per_txn": None}
            with open(args.heartbeat, "w") as f:
                f.write(f"{tag} {body}_{form} {time.time()}\n")
        # the checks: no lost write, the books balance
        def one(sql):
            _, rows, _, _ = c.execute(sql)
            return num(rows[0][0])
        verify = {"ledger_rows": one("SELECT COUNT(*) FROM gb_ledger"),
                  "ledger_expect": 2 * counts["transfer"],
                  "trades_rows": one("SELECT COUNT(*) FROM gb_trades"),
                  "trades_expect": 2 * counts["trade"],
                  "orders_rows": one("SELECT COUNT(*) FROM gb_orders"),
                  "orders_expect": counts["order"],
                  "accounts_sum_cents": one("SELECT SUM(balance) FROM gb_accounts"),
                  "accounts_sum_expect_cents": ROWS * 10000000}
        if ash:
            waits = {"wait_stats_delta": {k: [v[0] - wait0.get(k, (0, 0))[0], v[1] - wait0.get(k, (0, 0))[1]]
                                          for k, v in wait_stats(c).items()
                                          if v != wait0.get(k, (0, 0))},
                     "ash": ash_read(c)}
        try:
            c.execute("STOP")
        except (ConnectionError, kwp.KwpError):
            pass
    finally:
        try:
            proc.wait(timeout=60)
        except subprocess.TimeoutExpired:
            proc.kill()
    spike = cal = None
    if spike_out and os.path.exists(spike_out):
        spike, cal = parse_spike(spike_out)
    return {"tag": tag, "n": args.n, "cells": cells, "verify": verify, "spike": spike, "cal": cal,
            "waits": waits, "host_before": host_before, "host_after": host_state(),
            "ts_utc": time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime())}


def quiet_gate():
    t0 = time.time()
    while subprocess.run(["pgrep", "-x", "cc1plus"], capture_output=True).returncode == 0:
        time.sleep(5)
    return time.time() - t0


def cmd_run(args):
    os.makedirs(args.out, exist_ok=True)
    held = quiet_gate()
    print(f"quiet gate held {held:.0f} s", flush=True)
    total = args.rounds * 2
    done = 0
    for r in range(args.rounds):
        for k, arm in enumerate(("A", "B") if r % 2 == 0 else ("B", "A")):
            done += 1
            path = os.path.join(args.out, f"arm-{r + 1:02d}-{arm}.json")
            if os.path.exists(path):
                continue
            quiet_gate()
            # Both arms of a round run the cells in one order, and the order turns
            # every two rounds, so neither the arm nor its position carries it. (The
            # first 20-round A/A tied the order to the arm and read the order's
            # effect as a difference between two identical binaries.)
            order_rev = (r // 2) % 2 == 1
            res = run_arm(args, f"{r + 1:02d}-{arm}", order_rev=order_rev,
                          ash=(done == total), seed=args.seed + r * 7)
            res.update({"round": r + 1, "arm": arm, "position": k, "order_rev": order_rev})
            with open(path, "w") as f:
                json.dump(res, f)
            print(f"round {r + 1}/{args.rounds} arm {arm} done", flush=True)


def cmd_probe(args):
    """Each body in each form, 50 transactions, the refusals printed whole."""
    spike_out = os.path.join(args.run_dir, "spike-probe.txt") if args.spike else None
    proc, c = start(args.bin, os.path.join(args.run_dir, "srv"), args.port, spike_out, args.server_cpus, False)
    try:
        load(c)
        run = Runner(c)
        for body, form in CELLS:
            phase(c, f"{body}_{form}")
            fn = run.explicit if form == "explicit" else run.today
            for p in draws(body, 50, 5):
                try:
                    ok = fn(body, p)
                except kwp.KwpError as e:
                    print(f"{body} {form}: REFUSED {e.as_reply_line()}")
                    try:
                        c.rollback()
                    except Exception:
                        pass
                    break
            else:
                print(f"{body} {form}: 50 ran")
        counter = CountingSock(c.sock)
        c.sock = counter
        for body, form in CELLS:
            fn = run.explicit if form == "explicit" else run.today
            w0, b0 = counter.writes, counter.bytes
            for p in draws(body, 20, 9):
                fn(body, p)
            print(f"M4 {body} {form}: {(counter.writes - w0) / 20:.1f} client writes (round trips) and "
                  f"{(counter.bytes - b0) / 20:.0f} bytes a transaction")
        c.sock = counter._sock
        for q in ("SELECT COUNT(*) FROM gb_ledger", "SELECT COUNT(*) FROM gb_trades",
                  "SELECT COUNT(*) FROM gb_orders", "SELECT SUM(balance) FROM gb_accounts"):
            _, rows, _, _ = c.execute(q)
            print(q, num(rows[0][0]))
        try:
            c.execute("STOP")
        except (ConnectionError, kwp.KwpError):
            pass
    except Exception:
        proc.kill()
        raise
    proc.wait(timeout=60)


# ---- the report ----------------------------------------------------------------------

def med(xs):
    return statistics.median(xs)


def load_arms(out):
    arms = []
    for p in sorted(glob.glob(os.path.join(out, "arm-*.json"))):
        with open(p) as f:
            arms.append(json.load(f))
    return arms


def bootstrap_spread(a_vals, b_vals, R, draws_n=4000, seed=1):
    """The spread of the A/A ratio of medians over R rounds drawn from the pairs."""
    r = random.Random(seed)
    n = len(a_vals)
    ratios = []
    for _ in range(draws_n):
        idx = [r.randrange(n) for _ in range(R)]
        ratios.append(med([a_vals[i] for i in idx]) / med([b_vals[i] for i in idx]))
    ratios.sort()
    lo = int(0.025 * len(ratios))
    return {"min": ratios[0], "p2_5": ratios[lo], "p97_5": ratios[len(ratios) - 1 - lo],
            "max": ratios[-1], "sd": statistics.pstdev(ratios)}


def span_d(arm, key, part):
    """D of a cell, us a transaction: the sum of DispatchInner's spans over an
    explicit transaction's statements, or the CALL's own span (which holds its
    body's). `part` is `inner_ticks` (rdtsc) or `inner_cpu` (thread CPU time)."""
    slots = per_txn(arm, key)
    if key.endswith("_today"):
        slots = {t: p for t, p in slots.items() if t.startswith("CALL ")}
    return sum(p[part][0] for p in slots.values() if part in p) / 1000.0


def cmd_report(args):
    for out in args.out:
        arms = load_arms(out)
        print(f"## {out}: {len(arms)} arms")
        metrics = [("process_cpu_us_per_txn", None), ("client_wall_us_per_txn", None)]
        if all(a.get("spike") for a in arms):
            metrics += [("D by thread CPU", "inner_cpu"), ("D by rdtsc", "inner_ticks")]
        for metric, part in metrics:
            print(f"### {metric}: median of all arms; A/A ratio of medians (A over B) by R (bootstrap, 95% interval)")
            for body, form in CELLS:
                key = f"{body}_{form}"
                by = {}
                for a in arms:
                    by.setdefault(a["round"], {})[a["arm"]] = (span_d(a, key, part) if part
                                                                 else a["cells"][key][metric])
                pairs = [(v["A"], v["B"]) for _, v in sorted(by.items()) if "A" in v and "B" in v]
                if len(pairs) < 3:
                    continue
                av, bv = [p[0] for p in pairs], [p[1] for p in pairs]
                pair_ratio = [a / b for a, b in pairs]
                row = [f"{key}: {med(av + bv):.2f} us", f"pairs={len(pairs)}",
                       f"all-rounds ratio={med(av) / med(bv):.4f}",
                       f"per-pair sd={statistics.pstdev(pair_ratio) * 100:.2f}%"]
                for R in (5, 10, 20):
                    if R <= len(pairs) or R == 5:
                        s = bootstrap_spread(av, bv, R)
                        row.append(f"R={R}: [{(s['p2_5'] - 1) * 100:+.2f}%, {(s['p97_5'] - 1) * 100:+.2f}%]")
                print("  " + " | ".join(row))


def per_txn(arm, phase_name):
    """{slot: {part: ns per transaction}} of a phase of one arm."""
    out = {}
    n = arm["n"]
    for slot, parts in (arm["spike"] or {}).items():
        ph, _, text = slot.partition("|")
        if ph == phase_name:
            out[text] = {k: (v[0] / n, v[1] / n) for k, v in parts.items()}
    return out


def kind_of(text):
    """The statement kind of a slot: an explicit statement's text names it; a
    call's body statement (`gb_<body>_today#<i>`) is read off the template."""
    for k in ("INSERT", "UPDATE", "SELECT"):
        if text.startswith(k):
            return k
    if "#" in text and text.startswith("gb_"):
        name, _, i = text.partition("#")
        for b in BODY_OF.values():
            if name == b["name"] + "_today":
                src = b["today"].split(" AS", 1)[1]
                return re.findall(r"(?:^|;)\s*(UPDATE|INSERT|SELECT)", src)[int(i)]
    return "OTHER"


def partition(text, form, P):
    """One slot's parts as the disjoint columns of the report, ns per transaction.
    Top-level parts are disjoint inside DispatchInner's span; `write` is derived."""
    g = lambda k: P.get(k, (0.0, 0.0))[0]
    span = g("inner_ticks")
    row = {"kwp_bind": g("kwp_bind"), "parse": g("parse") + g("materialize") + g("call_parse") + g("call_bind_text")
           + g("call_bind_kept"), "bind": g("bind"),
           "compile": g("compile_where") + g("compile_set") + g("compile_chain") + g("compile_sel"),
           "ins_compile": g("ins_eval") + g("ins_norm"), "scope": g("scope"), "returning": g("returning")}
    kind = kind_of(text)
    if kind == "INSERT":
        row["descent"] = g("place")
        row["claim"] = g("claim") + g("claim_row")
        row["qualify"] = 0.0
        row["write"] = g("ins_row") - g("claim_row") - g("place")
        top = g("claim") + g("ins_row")
    elif kind == "UPDATE":
        row["descent"] = g("locate")
        row["claim"] = g("claim")
        row["qualify"] = g("qualify")
        row["write"] = g("apply") - g("qualify") - g("claim")
        top = g("locate") + g("apply")
    elif kind == "SELECT":
        row["descent"] = g("locate")
        row["claim"] = g("claim")
        row["qualify"] = g("qualify")
        row["write"] = g("row_read")  # the locking read's read-back of the claimed row
        top = g("locate") + g("claim") + g("qualify") + g("row_read")
    else:
        row["descent"] = row["claim"] = row["qualify"] = row["write"] = 0.0
        top = g("begin") + g("commit") + g("call_parse") + g("call_bind_text") + g("call_bind_kept")
        row["begin_commit"] = g("begin") + g("commit")
    row["span"] = span
    counted = (g("materialize") + g("parse") + g("bind") + g("compile_where") + g("compile_set") + g("compile_chain")
               + g("compile_sel") + g("ins_eval") + g("ins_norm") + g("scope") + g("returning") + top)
    row["other"] = span - counted
    return row


COLS = ["kwp_bind", "parse", "bind", "compile", "ins_compile", "descent", "claim", "qualify", "write",
        "returning", "scope", "begin_commit", "other", "span"]


def cmd_parts(args):
    arms = [a for out in args.out for a in load_arms(out) if a.get("spike")]
    print(f"{len(arms)} spiked arms; medians per transaction; us/txn")
    cal = arms[0]["cal"]
    print("calibration:", {k: round(v, 3) for k, v in cal.items() if k != "ns_per_tick"})
    for body, form in CELLS:
        ph = f"{body}_{form}"
        per_arm = [per_txn(a, ph) for a in arms]
        slots = sorted(set().union(*[set(x) for x in per_arm]))
        rows = {}
        for sl in slots:
            cols = {c: [] for c in COLS}
            for x in per_arm:
                if sl in x:
                    r = partition(sl, form, x[sl])
                    for c in COLS:
                        cols[c].append(r.get(c, 0.0))
            rows[sl] = {c: med(v) / 1000.0 for c, v in cols.items() if v}
        if form == "today":
            call = [sl for sl in rows if sl.startswith("CALL ")][0]
            body_span = sum(r["span"] for sl, r in rows.items() if sl != call)
            rows[call]["other"] -= body_span
            denom = rows[call]["span"]
        else:
            denom = sum(r["span"] for r in rows.values())
        print(f"\n### {ph}: denominator (sum of DispatchInner spans) = {denom:.2f} us/txn")
        print("| slot | " + " | ".join(COLS) + " |")
        for sl, r in rows.items():
            short = sl if len(sl) < 70 else sl[:67] + "..."
            print(f"| {short} | " + " | ".join(f"{r.get(c, 0):.2f}" for c in COLS) + " |")
        print("shares of the denominator (%):")
        for sl, r in rows.items():
            short = sl if len(sl) < 70 else sl[:67] + "..."
            print(f"| {short} | " + " | ".join(f"{100 * r.get(c, 0) / denom:.1f}" for c in COLS) + " |")


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    for name in ("run", "probe"):
        s = sub.add_parser(name)
        s.add_argument("--bin", required=True)
        s.add_argument("--run-dir", required=True)
        s.add_argument("--port", type=int, default=15761)
        s.add_argument("--server-cpus", default="0-7")
        s.add_argument("--client-cpus", default="8-23")
        s.add_argument("--spike", action="store_true", help="the binary is the spiked build")
        if name == "run":
            s.add_argument("--out", required=True)
            s.add_argument("--rounds", type=int, default=5)
            s.add_argument("--n", type=int, default=3000)
            s.add_argument("--seed", type=int, default=20261201)
            s.add_argument("--heartbeat", default=None)
    r = sub.add_parser("report")
    r.add_argument("--out", action="append", required=True)
    q = sub.add_parser("parts")
    q.add_argument("--out", action="append", required=True)
    args = p.parse_args()
    if args.cmd == "report":
        return cmd_report(args)
    if args.cmd == "parts":
        return cmd_parts(args)
    if getattr(args, "client_cpus", None):
        os.sched_setaffinity(0, set(range(int(args.client_cpus.split("-")[0]), int(args.client_cpus.split("-")[1]) + 1)))
    if args.cmd == "run" and args.heartbeat is None:
        args.heartbeat = os.path.join(args.out, "heartbeat")
    return cmd_run(args) if args.cmd == "run" else cmd_probe(args)


if __name__ == "__main__":
    main()
