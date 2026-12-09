#!/usr/bin/env python3
"""Read-only: where one Delivery's time goes at C02m (TMPL-AB-001 close, reading 5(b)).
Reads runs/<cell>-<arm>-r<n>/collect.json (sys.statement_stats at the collector's start and end) and driver.json.
In the rig directory: python3 -I delivery_sum.py; in the archive: python3 -I delivery_sum.py . collect-waits.json"""
import json, sys
RUNS = sys.argv[1] if len(sys.argv) > 1 else "runs"          # the per-run directories
COLLECT = sys.argv[2] if len(sys.argv) > 2 else "collect.json"  # "collect-waits.json" in the archive

# Delivery's statements, matched by shape-text prefix; (name, prefix)
DL = [("no first", "SELECT no_key FROM oc_new_order"), ("no delete", "DELETE FROM oc_new_order"), ("orders read", "SELECT o_c_key FROM oc_orders"),
      ("orders upd", "UPDATE oc_orders SET o_carrier_id"), ("ol deliver upd", "UPDATE oc_order_line SET ol_delivery_d"),
      ("SUM(ol_amount)", "SELECT SUM(ol_amount)"), ("cust upd", "UPDATE oc_customer SET c_balance = c_balance + ")]
TX = [("BEGIN", "BEGIN"), ("COMMIT", "COMMIT")]


def delta(tag):
    c = json.load(open(f"{RUNS}/{tag}/{COLLECT}"))
    s0 = {r[0]: r for r in c["engine_start"]["statement_stats"]}
    out = {}
    for r in c["engine_end"]["statement_stats"]:
        b = s0.get(r[0])
        calls = r[1] - (b[1] if b else 0); tot = r[3] - (b[3] if b else 0); cpu = r[8] - (b[8] if b else 0)
        for name, pre in DL + TX:
            if r[0].startswith(pre):
                o = out.setdefault(name, [0, 0, 0]); o[0] += calls; o[1] += tot; o[2] += cpu
    return out, c["window_ns"]


print("per-run: statement_stats delta over the collector's window; calls, mean elapsed us a call, mean cpu us a call")
for rep in (1, 2, 3):
    for arm in "AB":
        tag = f"C02m-{arm}-r{rep}"
        s, win = delta(tag)
        d = json.load(open(f"{RUNS}/{tag}/driver.json"))
        inp = d["inputs"]; q = d["series"]["delivery_queue_1s"]
        n_ok = s["ol deliver upd"][0]  # one per district delivered
        print(f"== {tag}  collector window {(win[1]-win[0])/1e9:.1f} s; driver: deliveries_run {inp['deliveries_run']} queued {inp['deliveries_queued']} "
              f"lost_race {inp['delivery_lost_race']} skipped {inp['districts_skipped']} workers {d['delivery_workers']}; "
              f"queue depth 1s: mean {sum(q)/len(q):.1f} max {max(q)} last {q[-1]}; "
              f"driver mean {d['tx']['delivery']['mean_ms']:.1f} ms p50 {d['tx']['delivery']['p50_ms']:.1f} ms")
        tot_el = tot_cpu = 0.0
        for name, _ in DL:
            if name not in s:
                print(f"   {name:16s} no shape row in statement_stats"); continue
            c, el, cp = s[name]
            per_ok = c / n_ok
            print(f"   {name:16s} calls {c:8d}  elapsed {el/c:8.1f} us  cpu {cp/c:7.1f} us  calls per district delivered {per_ok:.3f}  -> elapsed per district {el/n_ok:8.1f} us")
            tot_el += el / n_ok; tot_cpu += cp / n_ok
        bg, cm = s["BEGIN"], s["COMMIT"]
        be, ce = bg[1] / bg[0], cm[1] / cm[0]
        dist = 10 - inp["districts_skipped"] / max(1, inp["deliveries_run"])
        print(f"   one district delivered (summed over the shapes above): elapsed {tot_el:.1f} us, cpu {tot_cpu:.1f} us; districts a Delivery {dist:.2f}")
        print(f"   BEGIN {be:.1f} us, COMMIT {ce:.1f} us a call (every transaction type's mean)")
        total = tot_el * dist + be + ce
        print(f"   ONE DELIVERY, server-side elapsed of its statements: {total/1000:.2f} ms  (cpu part {tot_cpu*dist/1000:.2f} ms); "
              f"driver's queued->completed mean {d['tx']['delivery']['mean_ms']:.1f} ms, p50 {d['tx']['delivery']['p50_ms']:.1f} ms")
        lam = inp["deliveries_queued"] / d["measure_s"]
        S = total / 1000
        print(f"   arrival {lam:.0f} Deliveries/s, workers {d['delivery_workers']}; server-side service {S:.2f} ms -> worker busy share at least {lam*S/1000/d['delivery_workers']:.2f} of the pool "
              f"(server time only; client round trips not counted); Little: mean in system {lam*d['tx']['delivery']['mean_ms']/1000:.1f}")
        mq = sum(q) / len(q)
        W = d["tx"]["delivery"]["mean_ms"]
        wq = mq / lam * 1000
        print(f"   Little on the driver's own queue (sampled once a second, queue length only, workers' in-service Deliveries not in it): mean queue {mq:.1f} / arrival {lam:.0f} a s = "
              f"{wq:.1f} ms queue wait of the mean {W:.1f} ms; the rest, {W - wq:.1f} ms, is the worker's own run (statements, round trips); "
              f"share of the mean that is queue: {wq / W:.2f}")
        print(f"   queue depth by 10 s block: " + " ".join(f"{sum(q[i:i+10])/len(q[i:i+10]):.1f}" for i in range(0, len(q), 10)))
