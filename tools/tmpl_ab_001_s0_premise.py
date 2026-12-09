#!/usr/bin/env python3
"""TMPL-AB-001-S0's premise (workorder-tmpl-ab-001-a-body-kept-compiled.md §5, S0).

What a templated call pays per part, read inside the server, on the consumer
bodies of the order's Q2 (a):

  gb_transfer, gb_trade, gb_order_entry   GB's three bodies in their `target`
                                          form (`tools/gb_bodies.py`): carriage
                                          and `CHECK`, which GB-S0 could not run;
  oc_pay, oc_no_l10_d1, oc_dl, oc_dlw1,   the perf archive's templates, transcribed
  oc_sl, oc_os                            from its driver (`db-perf-archive`
                                          `c52b168`, `harness/oltpc/src/tmpl.rs`):
                                          Payment, a ten-line NewOrder of district
                                          1, one district's Delivery, the whole
                                          Delivery's body for one district,
                                          StockLevel over 20 orders' lines and
                                          OrderStatus' read of one order's lines.

The server is a build of the commit with the spike's counters
(`bench/v3.6.28/archive/tmpl-ab-001-s0-premise-*/spike/`, never committed to
the engine). One fresh server an arm; the cells of an arm run in an order
turned by one cell at every arm. Each `CALL` is sent as the archive's driver sends
it: a named statement with `?` parameters bound at each execution, NewOrder's
unnamed. The server's per-part times come back at its exit.

    probe   tools/tmpl_ab_001_s0_premise.py probe --bin <server copy> --run-dir <dir>
    run     tools/tmpl_ab_001_s0_premise.py run --bin <server copy> --run-dir <dir> --out <dir> --arms N
    bytes   tools/tmpl_ab_001_s0_premise.py bytes --bin <server copy> --run-dir <dir> --out <dir>
    report  tools/tmpl_ab_001_s0_premise.py report --out <dir>

`bytes` is one arm under `TMPL_SPIKE_BYTES` (the heap bytes a part leaves
live and asks for); its times are not read.
"""

import argparse
import glob
import json
import os
import random
import statistics
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gb_bodies  # noqa: E402
import gb_s0_premise as gb  # noqa: E402
import kwp  # noqa: E402

ROWS = gb.ROWS
WARM = 200
CELLS = ["gb_transfer", "gb_trade", "gb_order_entry", "oc_pay", "oc_no_l10_d1", "oc_dl", "oc_dlw1", "oc_sl", "oc_os"]

# ---- the archive's schema and templates (db-perf-archive c52b168) ---------------

CUSTOMERS = 300   # a district (the archive loads 3,000)
STOCK = 5000      # items of warehouse 1 (the archive loads 100,000)
LINES = 10


def _addr(p):
    return f"{p}_street_1 varchar(20), {p}_street_2 varchar(20), {p}_city varchar(20), {p}_state varchar(16), {p}_zip varchar(16)"


OC_SCHEMA = [
    f"CREATE TABLE oc_warehouse (w_id int64 PRIMARY KEY, w_name varchar(16), {_addr('w')}, w_tax int64, w_ytd int64) BTREE",
    f"CREATE TABLE oc_district (d_key int64 PRIMARY KEY, d_w_id int64, d_id int64, d_name varchar(16), {_addr('d')}, "
    "d_tax int64, d_ytd int64, d_next_o_id int64) BTREE",
    f"CREATE TABLE oc_customer (c_key int64 PRIMARY KEY, c_d_key int64, c_id int64, c_first varchar(16), c_middle varchar(16), "
    f"c_last varchar(16), {_addr('c')}, c_phone varchar(16), c_since int64, c_credit varchar(16), c_credit_lim int64, "
    "c_discount int64, c_balance int64, c_ytd_payment int64, c_payment_cnt int64, c_delivery_cnt int64, c_data varchar(500)) BTREE",
    "CREATE TABLE oc_history (h_id int64 PRIMARY KEY, h_c_key int64, h_d_key int64, h_date int64, h_amount int64, "
    "h_data varchar(24)) HEAP",
    "CREATE TABLE oc_new_order (no_key int64 PRIMARY KEY, no_d_key int64, no_o_id int64) BTREE",
    "CREATE TABLE oc_orders (o_key int64 PRIMARY KEY, o_d_key int64, o_id int64, o_c_key int64, o_entry_d int64, "
    "o_carrier_id int64, o_ol_cnt int64, o_all_local int64) BTREE",
    "CREATE TABLE oc_order_line (ol_key int64 PRIMARY KEY, ol_o_key int64, ol_o_id int64, ol_number int64, ol_i_id int64, "
    "ol_supply_w_id int64, ol_s_key int64, ol_delivery_d int64, ol_quantity int64, ol_amount int64, "
    "ol_dist_info varchar(24)) BTREE",
    "CREATE TABLE oc_stock (s_key int64 PRIMARY KEY, s_w_id int64, s_i_id int64, s_quantity int64, "
    + ", ".join(f"s_dist_{i:02d} varchar(24)" for i in range(1, 11))
    + ", s_ytd int64, s_order_cnt int64, s_remote_cnt int64, s_data varchar(50)) BTREE",
    "CREATE INDEX oc_orders_cust ON oc_orders (o_c_key)",
    "CREATE INDEX oc_customer_name ON oc_customer (c_d_key, c_last, c_first)",
]

HEAD, LINE = 19, 9


def _field(at, n):
    return f"SUBSTRING($v,{at},{n})::int64"


def new_order_template(lines, d):
    params = ["dk int64", "v varchar(200)"] + [f"s{i} int64" for i in range(1, lines + 1)]
    b = ["UPDATE oc_district SET d_next_o_id=d_next_o_id+1 WHERE d_key=$dk RETURNING d_next_o_id INTO $nx;",
         f"INSERT INTO oc_orders VALUES($dk*10000000+$nx-1,$dk,$nx-1,{_field(1, 12)},2000000,0,{lines},{_field(13, 1)}) "
         "RETURNING o_key,o_id INTO $o,$oi;",
         "INSERT INTO oc_new_order VALUES($o,$dk,$oi);"]
    for i in range(1, lines + 1):
        at = HEAD + 1 + (i - 1) * LINE
        q, p, r = _field(at, 2), _field(at + 2, 6), _field(at + 8, 1)
        b.append(f"UPDATE oc_stock SET s_quantity=s_quantity-{q}+CASE WHEN s_quantity>={q}+10 THEN 0 ELSE 91 END,"
                 f"s_ytd=s_ytd+{q},s_order_cnt=s_order_cnt+1,s_remote_cnt=s_remote_cnt+{r} WHERE s_key=$s{i} "
                 f"RETURNING s_dist_{d:02d} INTO $d{i};")
        b.append(f"INSERT INTO oc_order_line VALUES($o*100+{i},$o,$oi,{i},MOD($s{i},1000000),$s{i}/1000000,$s{i},0,{q},"
                 f"{q}*{p},$d{i});")
    return f"CREATE TEMPLATE oc_no_l{lines}_d{d} ({', '.join(params)}) AS\n" + "\n".join(b) + "\nEND"


PAYMENT = """CREATE TEMPLATE oc_pay (w int64, dk int64, ck int64, amt int64, hid int64, bc varchar(100)) AS
  UPDATE oc_warehouse SET w_ytd = w_ytd + $amt WHERE w_id = $w RETURNING w_name INTO $w_name;
  UPDATE oc_district SET d_ytd = d_ytd + $amt WHERE d_key = $dk RETURNING d_name INTO $d_name;
  UPDATE oc_customer SET c_balance = c_balance - $amt, c_ytd_payment = c_ytd_payment + $amt, c_payment_cnt = c_payment_cnt + 1, c_data = CASE WHEN c_credit = 'BC' THEN SUBSTRING($bc || c_data, 1, 500) ELSE c_data END WHERE c_key = $ck;
  INSERT INTO oc_history VALUES ($hid, $ck, $dk, 2000000, $amt, SUBSTRING($w_name || '    ' || $d_name, 1, 24));
  SELECT c_first, c_middle, c_last, c_street_1, c_street_2, c_city, c_state, c_zip, c_phone, c_since, c_credit, c_credit_lim, c_discount, c_balance FROM oc_customer WHERE c_key = $ck;
END"""

DELIVERY = """CREATE TEMPLATE oc_dl (ok int64, lo int64, hi int64, car int64, ck int64, amt int64) AS
  SELECT no_d_key INTO $g FROM oc_new_order WHERE no_key = $ok FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok RETURNING o_c_key INTO $c;
  CHECK ($c = $ck);
  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $lo AND ol_key <= $hi;
  UPDATE oc_customer SET c_balance = c_balance + $amt, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $ck;
END"""

# The whole Delivery's body for one district (the archive's `oc_dlw` writes it ten times).
DLW_DISTRICT = 3
DELIVERY_ONE = f"""CREATE TEMPLATE oc_dlw1 (w int64, car int64) AS
  SELECT no_key INTO $ok1 OPTIONAL FROM oc_new_order WHERE no_key >= $w * 1000000000 + {DLW_DISTRICT}0000000 AND no_key <= $w * 1000000000 + {DLW_DISTRICT}0000000 + 9999999 ORDER BY no_key LIMIT 1 FOR UPDATE;
  DELETE FROM oc_new_order WHERE no_key = $ok1;
  UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok1 RETURNING o_c_key INTO $c1;
  UPDATE oc_order_line SET ol_delivery_d = 3000000 WHERE ol_key >= $ok1 * 100 AND ol_key <= $ok1 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt1;
  UPDATE oc_customer SET c_balance = c_balance + $amt1, c_delivery_cnt = c_delivery_cnt + 1 WHERE c_key = $c1;
END"""

STOCK_LEVEL = """CREATE TEMPLATE oc_sl (lo int64, hi int64, t int64) AS
  SELECT COUNT(DISTINCT oc_stock.s_i_id) FROM oc_order_line JOIN oc_stock ON oc_stock.s_key = oc_order_line.ol_s_key WHERE oc_order_line.ol_key >= $lo AND oc_order_line.ol_key <= $hi AND oc_stock.s_quantity < $t;
END"""

ORDER_STATUS = """CREATE TEMPLATE oc_os (lo int64, hi int64) AS
  SELECT ol_i_id, ol_supply_w_id, ol_quantity, ol_amount, ol_delivery_d FROM oc_order_line WHERE ol_key >= $lo AND ol_key <= $hi;
END"""

TEMPLATES = {
    "gb_transfer": gb_bodies.TRANSFER["target"],
    "gb_trade": gb_bodies.TRADE["target"],
    "gb_order_entry": gb_bodies.ORDER_ENTRY["target"],
    "oc_pay": PAYMENT,
    "oc_no_l10_d1": new_order_template(LINES, 1),
    "oc_dl": DELIVERY,
    "oc_dlw1": DELIVERY_ONE,
    "oc_sl": STOCK_LEVEL,
    "oc_os": ORDER_STATUS,
}
ARITY = {"gb_transfer": 3, "gb_trade": 5, "gb_order_entry": 5, "oc_pay": 6, "oc_no_l10_d1": 2 + LINES, "oc_dl": 6,
         "oc_dlw1": 2, "oc_sl": 3, "oc_os": 2}
DL_DISTRICT = 2


def d_key(d):
    return 100 + d


def c_key(dk, c):
    return dk * 100000 + c


def o_key(dk, o):
    return dk * 10000000 + o


def load(c, orders):
    """GB's four tables and the archive's, warehouse 1; `orders` undelivered
    orders of ten lines each in the two Delivery districts."""
    for ddl in gb_bodies.SCHEMA + OC_SCHEMA:
        gb.run_sql(c, ddl)
    mi = gb.multi_insert
    mi(c, "gb_accounts", [f"({i}, {i % 997}, 100000.00)" for i in range(1, ROWS + 1)])
    mi(c, "gb_positions", [f"({i}, {i}, 1000000000, 1000000, 0, 20000)" for i in range(1, ROWS + 1)])
    mi(c, "gb_districts", [f"({i}, {i % 50}, 'd{i % 1000}', 7, 0, 1)" for i in range(1, ROWS + 1)])
    mi(c, "gb_stock", [f"({i}, {i % 50}, {i}, 1000000, 0, 0, 0, 'info')" for i in range(1, ROWS + 1)])
    a = "'street one', 'street two', 'city', 'ST', '123411111'"
    mi(c, "oc_warehouse", [f"(1, 'wname', {a}, 7, 0)"])
    mi(c, "oc_district", [f"({d_key(d)}, 1, {d}, 'dname{d}', {a}, 7, 0, 1)" for d in range(1, 11)])
    data = "x" * 300
    mi(c, "oc_customer", [
        f"({c_key(d_key(d), n)}, {d_key(d)}, {n}, 'first{n}', 'OE', 'last{n % 100}', {a}, '0123456789012345', 1, "
        f"'{'BC' if n % 10 == 0 else 'GC'}', 50000, 10, -10, 10, 1, 0, '{data}')"
        for d in range(1, 11) for n in range(1, CUSTOMERS + 1)])
    dist = ", ".join(f"'dist{i:02d}-info-of-24-chars.'" for i in range(1, 11))
    mi(c, "oc_stock", [f"({1000000 + i}, 1, {i}, 50, {dist}, 0, 0, 0, 'stockdata')" for i in range(1, STOCK + 1)])
    for d in (DL_DISTRICT, DLW_DISTRICT):
        dk = d_key(d)
        mi(c, "oc_orders", [f"({o_key(dk, o)}, {dk}, {o}, {c_key(dk, o % CUSTOMERS + 1)}, 1, 0, {LINES}, 1)"
                            for o in range(1, orders + 1)])
        mi(c, "oc_new_order", [f"({o_key(dk, o)}, {dk}, {o})" for o in range(1, orders + 1)])
        mi(c, "oc_order_line", [
            f"({o_key(dk, o) * 100 + n}, {o_key(dk, o)}, {o}, {n}, {n}, 1, {1000000 + n}, 0, 5, 100, 'dist')"
            for o in range(1, orders + 1) for n in range(1, LINES + 1)])
    for name, text in TEMPLATES.items():
        gb.run_sql(c, text)


# ---- the calls --------------------------------------------------------------------

i64, dec = gb.i64, gb.dec


def text(v):
    return (kwp.T_VARCHAR, 0, v.encode())


class Calls:
    def __init__(self, c, orders):
        self.c = c
        self.orders = orders  # preloaded orders a Delivery district
        self.hid = 0
        self.now = 1700000000
        self.next_dl = 0
        for name in CELLS:
            if name != "oc_no_l10_d1":  # the archive sends NewOrder unnamed
                c.prepare(name, self.sql(name))

    @staticmethod
    def sql(name):
        return f"CALL {name}({', '.join(['?'] * ARITY[name])})"

    def draws(self, name, n, seed):
        r = random.Random(seed)
        out = []
        for _ in range(n):
            if name == "gb_transfer":
                src = r.randint(1, ROWS)
                dst = r.randint(1, ROWS - 1)
                out.append([i64(src), i64(dst if dst < src else dst + 1), dec(r.randint(1, 5000))])
            elif name == "gb_trade":
                buyer = r.randint(1, ROWS)
                seller = r.randint(1, ROWS - 1)
                out.append([i64(buyer), i64(seller if seller < buyer else seller + 1), i64(r.randint(1, 500)),
                            i64(r.randint(1, 5)), i64(r.randint(1, 100))])
            elif name == "gb_order_entry":
                self.now += 1
                out.append([i64(r.randint(1, ROWS)), i64(r.randint(1, ROWS)), i64(r.randint(1, ROWS)),
                            i64(r.randint(1, 5)), i64(self.now)])
            elif name == "oc_pay":
                dk = d_key(r.randint(1, 10))
                self.hid += 1
                out.append([i64(1), i64(dk), i64(c_key(dk, r.randint(1, CUSTOMERS))), i64(r.randint(100, 500000)),
                            i64(self.hid), text("ck dk w amt and the rest of the bad credit data")])
            elif name == "oc_no_l10_d1":
                dk = d_key(1)
                items = sorted(r.sample(range(1, STOCK + 1), LINES))
                v = f"{c_key(dk, r.randint(1, CUSTOMERS)):012d}1{1:06d}" + "".join(
                    f"{r.randint(1, 10):02d}{r.randint(100, 10000):06d}0" for _ in items)
                out.append([i64(dk), text(v)] + [i64(1000000 + it) for it in items])
            elif name == "oc_dl":
                self.next_dl += 1
                dk = d_key(DL_DISTRICT)
                ok = o_key(dk, self.next_dl)
                out.append([i64(ok), i64(ok * 100), i64(ok * 100 + 99), i64(r.randint(1, 10)),
                            i64(c_key(dk, self.next_dl % CUSTOMERS + 1)), i64(LINES * 100)])
            elif name == "oc_dlw1":
                out.append([i64(1), i64(r.randint(1, 10))])
            else:  # the two reads, over the preloaded orders' lines of the whole Delivery's district
                dk = d_key(DLW_DISTRICT)
                first = r.randint(1, self.orders - 20)
                last = first + (19 if name == "oc_sl" else 0)
                p = [i64(o_key(dk, first) * 100), i64(o_key(dk, last) * 100 + 99)]
                out.append(p + [i64(r.randint(10, 20))] if name == "oc_sl" else p)
        return out

    def call(self, name, params):
        if name == "oc_no_l10_d1":
            return self.c.execute(self.sql(name), params)
        return self.c.execute(None, params, statement=name)


def tag_of(reply):
    """The completion tag of an `execute` reply, whatever its tuple's shape."""
    for part in reply:
        if isinstance(part, bytes):
            part = part.decode(errors="replace")
        if isinstance(part, str) and "CALLED" in part:
            return part
    return ""


def run_arm(args, tag, rotate, ash, seed, n, env_extra=None):
    run_dir = os.path.join(args.run_dir, "srv")
    spike_out = os.path.join(args.run_dir, f"spike-{tag}.txt")
    for k, v in (env_extra or {}).items():
        os.environ[k] = v
    host_before = gb.host_state()
    proc, c = gb.start(args.bin, run_dir, args.port, spike_out, args.server_cpus, ash)
    for k in (env_extra or {}):
        del os.environ[k]
    cells, waits = {}, None
    try:
        load(c, WARM + n + 50)
        calls = Calls(c, WARM + n + 50)
        order = CELLS[rotate % len(CELLS):] + CELLS[:rotate % len(CELLS)]
        if ash:
            wait0 = gb.wait_stats(c)
        for name in order:
            gb.phase(c, "warm")
            for p in calls.draws(name, WARM, seed + 1):
                calls.call(name, p)
            ps = calls.draws(name, n, seed + 2)
            gb.phase(c, name)
            lat = []
            pc = time.perf_counter
            before = gb.cpu_s(proc.pid)
            t0 = pc()
            for p in ps:
                a = pc()
                reply = calls.call(name, p)
                lat.append((pc() - a) * 1e6)
                if "skipped=" in tag_of(reply):
                    raise SystemExit(f"{name}: a call skipped statements: {tag_of(reply)}")
            wall = pc() - t0
            cpu = gb.cpu_s(proc.pid) - before
            cells[name] = {"process_cpu_us_per_txn": cpu / n * 1e6, "client_wall_us_per_txn": wall / n * 1e6,
                           "latency_us": gb.pct(lat)}
            with open(args.heartbeat, "w") as f:
                f.write(f"{tag} {name} {time.time()}\n")
        gb.phase(c, "after")

        def one(sql):
            _, rows, _, _ = c.execute(sql)
            return gb.num(rows[0][0])
        each = WARM + n
        # name: [read, expected]
        verify = {"ledger_rows": [one("SELECT COUNT(*) FROM gb_ledger"), 2 * each],
                  "trades_rows": [one("SELECT COUNT(*) FROM gb_trades"), 2 * each],
                  "gb_orders_rows": [one("SELECT COUNT(*) FROM gb_orders"), each],
                  "accounts_sum_cents": [one("SELECT SUM(balance) FROM gb_accounts"), ROWS * 10000000],
                  "history_rows": [one("SELECT COUNT(*) FROM oc_history"), each],
                  # two districts preloaded, each delivered `each` times; district 1 gained `each`
                  "new_order_rows": [one("SELECT COUNT(*) FROM oc_new_order"), 2 * (each + 50) - 2 * each + each],
                  "order_line_delivered": [one("SELECT COUNT(*) FROM oc_order_line WHERE ol_delivery_d = 3000000"),
                                           2 * each * LINES],
                  "district1_next": [one(f"SELECT d_next_o_id FROM oc_district WHERE d_key = {d_key(1)}"), each + 1]}
        if ash:
            waits = {"wait_stats_delta": {k: [v[0] - wait0.get(k, (0, 0))[0], v[1] - wait0.get(k, (0, 0))[1]]
                                          for k, v in gb.wait_stats(c).items() if v != wait0.get(k, (0, 0))},
                     "ash": gb.ash_read(c)}
        try:
            c.execute("STOP")
        except (ConnectionError, kwp.KwpError):
            pass
    except BaseException:
        proc.kill()  # this arm's own server, by its pid
        raise
    proc.wait(timeout=60)
    spike = cal = None
    if os.path.exists(spike_out):
        spike, cal = gb.parse_spike(spike_out)
    return {"tag": tag, "n": n, "order": order, "cells": cells, "verify": verify, "spike": spike, "cal": cal,
            "waits": waits, "host_before": host_before, "host_after": gb.host_state(),
            "ts_utc": time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime())}


def cmd_run(args):
    os.makedirs(args.out, exist_ok=True)
    for k in range(args.arms):
        path = os.path.join(args.out, f"arm-{k + 1:02d}.json")
        if os.path.exists(path):
            continue
        res = run_arm(args, f"{k + 1:02d}", rotate=k, ash=(k == args.arms - 1), seed=args.seed + k * 7, n=args.n)
        bad = {name: pair for name, pair in res["verify"].items() if pair[0] != pair[1]}
        if bad:
            raise SystemExit(f"arm {k + 1}: checks failed (read, expected): {bad}")
        with open(path, "w") as f:
            json.dump(res, f)
        print(f"arm {k + 1}/{args.arms} done", flush=True)


def cmd_bytes(args):
    os.makedirs(args.out, exist_ok=True)
    res = run_arm(args, "bytes", rotate=0, ash=False, seed=args.seed, n=args.n, env_extra={"TMPL_SPIKE_BYTES": "1"})
    bad = {name: pair for name, pair in res["verify"].items() if pair[0] != pair[1]}
    if bad:
        raise SystemExit(f"bytes arm: checks failed (read, expected): {bad}")
    with open(os.path.join(args.out, "bytes.json"), "w") as f:
        json.dump(res, f)
    print("bytes arm done")


def cmd_probe(args):
    """Each cell, 30 calls, a refusal printed whole."""
    args.heartbeat = os.path.join(args.run_dir, "heartbeat")
    proc, c = gb.start(args.bin, os.path.join(args.run_dir, "srv"), args.port,
                       os.path.join(args.run_dir, "spike-probe.txt"), args.server_cpus, False)
    try:
        load(c, 100)
        calls = Calls(c, 100)
        for name in CELLS:
            gb.phase(c, name)
            try:
                for p in calls.draws(name, 30, 5):
                    reply = calls.call(name, p)
                print(f"{name}: 30 ran; last reply {tag_of(reply)!r}")
            except kwp.KwpError as e:
                print(f"{name}: REFUSED {e.as_reply_line()}")
        _, rows, _, _ = c.execute("SELECT name, statements, state, kept, kept_parses, plans FROM sys.templates")
        for r in rows:
            print("sys.templates:", [x.decode() if isinstance(x, bytes) and len(x) != 8 else gb.num(x) for x in r])
        try:
            c.execute("STOP")
        except (ConnectionError, kwp.KwpError):
            pass
    except BaseException:
        proc.kill()
        raise
    proc.wait(timeout=60)


# ---- the report ---------------------------------------------------------------------

HEAD_PARTS = ["call_head", "call_parse", "call_find", "call_args", "begin", "call_alloc", "call_bind_text",
              "call_bind_kept"]
# `call_carry` (BindCarried) runs inside its statement's BodyScope, so the spike
# files it under the body statement's slot, not the CALL's: it is a statement part.
CALL_PARTS = ["call_bind_carried", "call_check", "commit", "call_tail"]
STMT_PARTS = ["materialize", "parse", "bind", "compile_where", "compile_set", "compile_sel", "compile_chain",
              "write_plan", "ins_eval", "ins_norm", "locate", "claim", "claim_row", "qualify", "apply", "row_read",
              "ins_row", "place", "place_locate", "returning", "ret_parse", "ret_resolve", "ret_items", "ret_type",
              "ret_trail", "ret_read", "scope", "call_carry", "step_copy", "set_copy", "sel_copy"]
# What a kept form would not run again (the compile-like parts), by what removes it.
SUMS = [("keyed update's compile (compile_where + compile_set)", ["compile_where", "compile_set"], "U"),
        ("stored clause resolved (write_plan)", ["write_plan"], "UD"),
        ("RETURNING, whole", ["returning"], "UI"),
        ("  its front end (ret_parse + ret_resolve + ret_items)", ["ret_parse", "ret_resolve", "ret_items"], "UI"),
        ("  its read-back (ret_read)", ["ret_read"], "UI"),
        ("INSERT's compile-like part (ins_eval + ins_norm)", ["ins_eval", "ins_norm"], "I"),
        ("FOR UPDATE read's compile (compile_where + compile_sel)", ["compile_where", "compile_sel"], "L"),
        ("delete's compile (compile_where)", ["compile_where"], "D"),
        ("plain read's compile (compile_chain)", ["compile_chain"], "S"),
        ("kept parse materialized (materialize, the write's)", ["materialize"], "UILDS"),
        ("copy probes (step_copy + set_copy + sel_copy)", ["step_copy", "set_copy", "sel_copy"], "UILDS")]


def kind_of(row):
    """U keyed or window update, I insert, L locking read, D delete, S plain read."""
    if row["apply"] > 0:
        return "U"
    if row["ins_row"] > 0:
        return "I"
    if row["compile_sel"] > 0:
        return "L"
    if row["compile_chain"] > 0:
        return "S"
    return "D"


def cmd_report(args):
    arms = [a for a in gb.load_arms(args.out) if a.get("spike")]
    print(f"{len(arms)} arms; medians over arms; us a call")
    print("calibration:", {k: round(v, 3) for k, v in arms[0]["cal"].items() if k != "ns_per_tick"})
    out = {}
    for name in CELLS:
        per_arm = [gb.per_txn(a, name) for a in arms]
        slots = sorted(set().union(*[set(x) for x in per_arm]))

        def med(slot, part):
            vals = [x[slot][part][0] / 1000.0 for x in per_arm if slot in x and part in x[slot]]
            return statistics.median(vals) if vals else 0.0

        def cnt(slot, part):
            vals = [x[slot][part][1] for x in per_arm if slot in x and part in x[slot]]
            return statistics.median(vals) if vals else 0.0
        call = [s for s in slots if s.startswith("CALL ")][0]
        d = med(call, "inner_ticks")
        cell = {"D": d, "D_cpu": med(call, "inner_cpu"), "kwp_bind": med(call, "kwp_bind"),
                "process_cpu": statistics.median(a["cells"][name]["process_cpu_us_per_txn"] for a in arms),
                "client_p50": statistics.median(a["cells"][name]["latency_us"]["p50"] for a in arms),
                "call": {p: med(call, p) for p in HEAD_PARTS + CALL_PARTS}, "statements": {}}
        print(f"\n### {name}: D = {d:.2f} us (thread CPU {cell['D_cpu']:.2f}); kwp_bind {cell['kwp_bind']:.2f} outside D; "
              f"process CPU {cell['process_cpu']:.1f}; client p50 {cell['client_p50']:.1f}")
        print("call: " + ", ".join(f"{p} {cell['call'][p]:.2f} ({100 * cell['call'][p] / d:.1f} %)"
                                   for p in HEAD_PARTS + CALL_PARTS if cell["call"][p] > 0))
        for s in slots:
            if s == call:
                continue
            row = {p: med(s, p) for p in ["inner_ticks"] + STMT_PARTS}
            row["per_call"] = cnt(s, "inner_ticks")
            cell["statements"][s] = row
            print(f"  {s}: span {row['inner_ticks']:.2f} ({100 * row['inner_ticks'] / d:.1f} %) | " + ", ".join(
                f"{p} {row[p]:.2f}" for p in STMT_PARTS if row[p] >= 0.005))
        kinds = {s2: kind_of(r) for s2, r in cell["statements"].items()}
        count = {k: sum(1 for v in kinds.values() if v == k) for k in "UILDS"}
        print("  kinds: " + ", ".join(f"{k} x{n}" for k, n in count.items() if n))
        cell["sums"] = {}
        for label, parts, which in SUMS:
            total = sum(r[p] for s2, r in cell["statements"].items() if kinds[s2] in which for p in parts)
            cell["sums"][label.strip()] = total
            if total >= 0.005:
                print(f"  sum {label}: {total:.2f} ({100 * total / d:.1f} %)")
        covered = sum(r["inner_ticks"] for r in cell["statements"].values()) + sum(
            cell["call"][p] for p in ["call_head", "call_bind_carried", "call_check", "commit", "call_tail"])
        cell["loop_other"] = d - covered
        print(f"  the call's loop outside its statements and timers: {d - covered:.2f} ({100 * (d - covered) / d:.1f} %)")
        # The copy probes run in every arm, inside D and inside their statements' spans.
        probes = sum(r[p] for r in cell["statements"].values() for p in ("step_copy", "set_copy", "sel_copy"))
        cell["D_less_probes"] = d - probes
        print(f"  D less the copy probes the spike adds: {d - probes:.2f} (probes {probes:.2f}, "
              f"{100 * probes / d:.1f} % of D; the shares above are of D with them)")
        lat = {q: statistics.median(a["cells"][name]["latency_us"][q] for a in arms)
               for q in ("p0", "p25", "p50", "p95", "p99")}
        dmin = min(x[call]["inner_ticks"][0] / 1000.0 for x in per_arm)
        dmax = max(x[call]["inner_ticks"][0] / 1000.0 for x in per_arm)
        cell["latency"], cell["D_range"] = lat, [dmin, dmax]
        print(f"  D over arms {dmin:.2f} to {dmax:.2f}; client p0/p25/p50/p95/p99 "
              + " / ".join(f"{lat[q]:.1f}" for q in lat))
        out[name] = cell
    with open(os.path.join(args.out, "summary.json"), "w") as f:
        json.dump(out, f, indent=1)
    bpath = os.path.join(args.out, "bytes.json")
    if os.path.exists(bpath):
        with open(bpath) as f:
            b = json.load(f)
        print("\n### heap bytes a part leaves live (net) and asks for (gross), per execution")
        print("sizes:", {k: int(v) for k, v in b["cal"].items() if k.startswith("sizeof_")})
        for slot, parts in sorted(b["spike"].items()):
            ph, _, txt = slot.partition("|")
            if ph not in CELLS:
                continue
            for part, (net, gross) in sorted(parts.items()):
                if not part.endswith(".bytes"):
                    continue
                base = part[:-len(".bytes")]
                times = parts.get(base, [0, 0])[1]
                if times and base in ("compile_where", "compile_set", "compile_sel", "ins_eval", "ins_norm",
                                      "ret_items", "ret_parse", "materialize", "call_bind_text", "call_bind_kept",
                                      "call_alloc", "write_plan"):
                    print(f"  {ph} | {txt[:40]} | {base}: net {net / times:.0f} B, gross {gross / times:.0f} B")


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    for name in ("run", "probe", "bytes"):
        s = sub.add_parser(name)
        s.add_argument("--bin", required=True)
        s.add_argument("--run-dir", required=True)
        s.add_argument("--port", type=int, default=15771)
        s.add_argument("--server-cpus", default="0-7")
        s.add_argument("--client-cpus", default="8-23")
        s.add_argument("--seed", type=int, default=20261209)
        if name != "probe":
            s.add_argument("--out", required=True)
            s.add_argument("--n", type=int, default=2000)
            s.add_argument("--heartbeat", default=None)
        if name == "run":
            s.add_argument("--arms", type=int, default=6)
    r = sub.add_parser("report")
    r.add_argument("--out", required=True)
    args = p.parse_args()
    if args.cmd == "report":
        return cmd_report(args)
    lo, hi = args.client_cpus.split("-")
    os.sched_setaffinity(0, set(range(int(lo), int(hi) + 1)))
    if args.cmd != "probe" and args.heartbeat is None:
        os.makedirs(args.out, exist_ok=True)
        args.heartbeat = os.path.join(args.out, "heartbeat")
    return {"run": cmd_run, "probe": cmd_probe, "bytes": cmd_bytes}[args.cmd](args)


if __name__ == "__main__":
    main()
