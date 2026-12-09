import json, sys
KEYS = [("CALL", "CALL "), ("item read", "SELECT i_price"), ("stock read", "SELECT s_quantity"), ("wh read", "SELECT w_name"), ("cust read", "SELECT c_discount"),
        ("cust by name", "SELECT c_key FROM oc_customer"), ("stock upd", "UPDATE oc_stock"), ("ol insert", "INSERT INTO oc_order_line"), ("no delete", "DELETE FROM oc_new_order"),
        ("ol deliv upd", "UPDATE oc_order_line"), ("orders upd", "UPDATE oc_orders"), ("stock-level join", "SELECT COUNT(DISTINCT"), ("ol read", "SELECT ol_i_id"), ("no first", "SELECT no_key"), ("COMMIT", "COMMIT"), ("BEGIN", "BEGIN")]
def stats(tag):
    c = json.load(open(f"runs/{tag}/collect.json"))
    s0 = {r[0]: r for r in (c["engine_start"].get("statement_stats") or [])}
    out = {}
    for r in c["engine_end"]["statement_stats"]:
        b = s0.get(r[0])
        calls = r[1] - (b[1] if b else 0); tot = r[3] - (b[3] if b else 0); cpu = r[8] - (b[8] if b else 0)
        for name, pre in KEYS:
            if r[0].startswith(pre):
                o = out.setdefault(name, [0, 0, 0]); o[0] += calls; o[1] += tot; o[2] += cpu
    return out, bool(s0)
for case in ("C02m", "C04m", "C02x"):
    for rep in (1, 2, 3):
        a, wa = stats(f"{case}-A-r{rep}"); b, wb = stats(f"{case}-B-r{rep}")
        print(f"== {case} r{rep} (window delta: {wa and wb}) name: A cpu us/call -> B (ratio) | A elapsed us/call -> B (ratio) | calls A, B")
        for name, _ in KEYS:
            if name in a and name in b and a[name][0] and b[name][0]:
                ca, cb = a[name][2] / a[name][0], b[name][2] / b[name][0]
                ea, eb = a[name][1] / a[name][0], b[name][1] / b[name][0]
                print(f"   {name:16s} {ca:8.2f} -> {cb:8.2f} ({cb / ca:.3f}) | {ea:9.1f} -> {eb:9.1f} ({eb / ea:.3f}) | {a[name][0]}, {b[name][0]}")
