#!/usr/bin/env python3
"""KEY-AB-001-S4: runs the manual's two procedures on real servers.
1. A superblock 44 volume read out through a client and loaded into this build.
2. A bound outgrown: the table made again wider, its child's references rewritten."""
import os, shutil, signal, subprocess, sys, time
D = os.path.expanduser("~/bench-runs/key-ab-001-close")
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-key-ab-001/tools")
from ckdbs_cli import ServerConnection
W = f"{D}/drill"; shutil.rmtree(W, ignore_errors=True); os.makedirs(W)

def conf(tag, port):
    p = f"{W}/{tag}"; os.makedirs(p, exist_ok=True)
    open(f"{p}/kds.conf", "w").write(f"data_file = {p}/kds.db\nport = {port}\ncores = 1\n"
        f"buffer_pool_frames = 4096\nlog_dir = {p}\nlog_file = kds.log\n")
    return p
import atexit
LIVE = []
atexit.register(lambda: [p.kill() for p in LIVE if p.poll() is None])
def start(arm, tag, port):
    p = conf(tag, port)
    out = open(f"{p}/out.txt", "a")
    s = subprocess.Popen([f"{D}/src-{arm}/build-release/kds_server", "--config", f"{p}/kds.conf"], stdout=out, stderr=out, cwd=p)
    LIVE.append(s)
    for _ in range(100):
        if s.poll() is not None: return None, None
        try: return s, ServerConnection("127.0.0.1", port, timeout=30)
        except OSError: time.sleep(0.1)
    raise SystemExit("no start")
def stop(s, c):
    c.close(); s.send_signal(signal.SIGTERM); s.wait(30)
def ok(c, q):
    r = c.send_command(q)
    if r.startswith("ERR"): raise SystemExit(f"{q[:160]}\n  -> {r}")
    return r
def rows(c, q):
    r, t = c.rows(q)
    if r is None: raise SystemExit(f"{q}\n  -> {t}")
    return r
def show(c, q): print("  >", q[:150], "\n    ", c.send_command(q)[:330])
def lit(v, text): return "NULL" if v == "NULL" else (f"'{v}'" if text else v)

print("== 1. the old volume, superblock 44")
s, a = start("A", "old", 25444)
ok(a, "CREATE TABLE account (id int64 PRIMARY KEY, name varchar(16)) BTREE")
ok(a, "CREATE TABLE branch (no int32 PRIMARY KEY, city varchar(16)) BTREE")
ok(a, "CREATE TABLE order_line (w_id int32, d_id int32, o_id int64, qty int64, PRIMARY KEY (w_id, d_id, o_id)) BTREE")
ok(a, "CREATE TABLE shipment (carrier varchar(16), tracking int64, state int32, PRIMARY KEY (carrier, tracking)) HEAP")
ok(a, "CREATE TABLE note (line int64 REFERENCES order_line, ship int64 REFERENCES shipment, br int64 REFERENCES branch, acc int64 REFERENCES account, txt varchar(16)) HEAP")
for i in (5, 900, 281474976710655): ok(a, f"INSERT INTO account VALUES ({i}, 'a{i%1000}')")
for i in (-3, 0, 70000): ok(a, f"INSERT INTO branch VALUES ({i}, 'c{i}')")
for w in range(1, 4):
    for d in range(1, 4):
        for o in (1, 2, 70000): ok(a, f"INSERT INTO order_line VALUES ({w}, {d}, {o}, {w*100+d*10+o})")
for i in range(1, 13): ok(a, f"INSERT INTO shipment VALUES ('c{i%3}', {i}, {i})")
for i in (2, 5, 9): ok(a, f"DELETE FROM shipment WHERE tracking = {i}")
ol = rows(a, "SELECT keyidentity, w_id, d_id, o_id, qty FROM order_line")
sh = rows(a, "SELECT keyidentity, carrier, tracking, state FROM shipment")
br = rows(a, "SELECT keyidentity, no, city FROM branch")
ac = rows(a, "SELECT id, name FROM account")
n = 0
for i, l in enumerate(ol):
    ok(a, f"INSERT INTO note VALUES ({l[0]}, {sh[i%len(sh)][0]}, {br[i%3][0]}, {ac[i%3][0]}, 'n{i}')")
J = ("SELECT n.txt, o.w_id, o.d_id, o.o_id, o.qty, s.carrier, s.tracking, b.no, a.id FROM note AS n "
     "JOIN order_line AS o ON n.line = o.keyidentity JOIN shipment AS s ON n.ship = s.keyidentity "
     "JOIN branch AS b ON n.br = b.keyidentity JOIN account AS a ON n.acc = a.id")
want = sorted(map(tuple, rows(a, J)))
note = rows(a, "SELECT keyidentity, line, ship, br, acc, txt FROM note ORDER BY keyidentity")
sh = rows(a, "SELECT keyidentity, carrier, tracking, state FROM shipment ORDER BY keyidentity")
print("  joined rows", len(want), "shipment ids", [r[0] for r in sh])
print("  order_line ids", [r[0] for r in ol][:4])
stop(s, a)

print("== the new build refuses that volume")
def digest(): return subprocess.check_output(f"cat {W}/old/kds.db {W}/old/kds.db.wal/* | sha256sum", shell=True)
h = digest()
s, c = start("B", "old", 25444)
print("  volume unchanged by the refusal:", h == digest())
s2, a2 = start("A", "old", 25444); print("  the old build still opens it:", sorted(map(tuple, rows(a2, J))) == want); stop(s2, a2)
print("  server", "RAN" if s else "exited"); print("   ", open(f"{W}/old/out.txt").read().strip().splitlines()[-1][:400])
if s: stop(s, c)

print("== 2. the new volume")
s, b = start("B", "new", 25445)
r = b.send_command("CREATE TABLE order_line (w_id int32, d_id int32, o_id int64, qty int64, PRIMARY KEY (w_id, d_id, o_id)) BTREE"); print("   ", r)
ok(b, "CREATE TABLE account (id int64 PRIMARY KEY, name varchar(16)) BTREE")
ok(b, "CREATE TABLE branch (no int32 PRIMARY KEY, city varchar(16)) BTREE")
ok(b, "CREATE TABLE order_line (w_id int32, d_id int32, o_id int64, qty int64, PRIMARY KEY (w_id BITS 12, d_id BITS 4, o_id BITS 30)) BTREE")
ok(b, "CREATE TABLE shipment (carrier varchar(16), tracking int64, state int32, PRIMARY KEY (carrier, tracking)) HEAP")
ok(b, "CREATE TABLE note (line int64 REFERENCES order_line, ship int64 REFERENCES shipment, br int64 REFERENCES branch, acc int64 REFERENCES account, txt varchar(16)) HEAP")
for r in ac: ok(b, f"INSERT INTO account VALUES ({r[0]}, '{r[1]}')")
for r in br: ok(b, f"INSERT INTO branch (keyidentity, no, city) VALUES ({r[0]}, {r[1]}, '{r[2]}')")
for r in sh: ok(b, f"INSERT INTO shipment (keyidentity, carrier, tracking, state) VALUES ({r[0]}, '{r[1]}', {r[2]}, {r[3]})")
new = {}
for r in ol:
    q = rows(b, f"INSERT INTO order_line VALUES ({r[1]}, {r[2]}, {r[3]}, {r[4]}) RETURNING keyidentity"); new[r[0]] = q[0][0]
print("  order_line ids moved:", sum(k != v for k, v in new.items()), "of", len(new))
for r in note: ok(b, f"INSERT INTO note (keyidentity, line, ship, br, acc, txt) VALUES ({r[0]}, {new[r[1]]}, {r[2]}, {r[3]}, {r[4]}, '{r[5]}')")
got = sorted(map(tuple, rows(b, J))); print("  joined rows equal:", got == want, len(got))
show(b, "INSERT INTO shipment (keyidentity, carrier, tracking, state) VALUES (2, 'zz', 1, 1)")
ok(b, "INSERT INTO shipment VALUES ('zz', 1, 1)"); show(b, "SELECT keyidentity FROM shipment WHERE carrier = 'zz' AND tracking = 1")

show(b, "SELECT next_id FROM sys.tables WHERE name = 'account'")
print("== 3. a bound outgrown, the manual's own table")
CN = "SELECT c.txt, o.w_id, o.d_id, o.o_id, o.ol_number, o.qty FROM ln_note AS c JOIN ol AS o ON c.line = o.keyidentity"
GN = "SELECT g.v, c.txt FROM reply AS g JOIN ln_note AS c ON g.note = c.keyidentity"
KEY = "w_id int32, d_id int32, o_id int64, ol_number int32, qty int64, PRIMARY KEY (w_id BITS 12, d_id BITS %d, o_id BITS 26, ol_number BITS 6)"
ok(b, "CREATE TABLE ol (" + KEY % 4 + ") BTREE")
ok(b, "CREATE TABLE ln_note (line int64 REFERENCES ol, txt varchar(16)) HEAP")
ok(b, "CREATE TABLE reply (note int64 REFERENCES ln_note, v int64) HEAP")
for w in (1, 2):
    for d in (1, 15):
        for n in (1, 2, 3): ok(b, f"INSERT INTO ol VALUES ({w}, {d}, 70, {n}, {w*100+d+n})")
for i, r in enumerate(rows(b, "SELECT keyidentity FROM ol")): ok(b, f"INSERT INTO ln_note VALUES ({r[0]}, 'n{i}')")
ok(b, "DELETE FROM ln_note WHERE txt = 'n0'")
for r in rows(b, "SELECT keyidentity FROM ln_note"): ok(b, f"INSERT INTO reply VALUES ({r[0]}, {int(r[0])*10})")
show(b, "CREATE VIEW olv AS SELECT w_id, qty FROM ol")
cn, gn = sorted(map(tuple, rows(b, CN))), sorted(map(tuple, rows(b, GN)))
ok(b, "CREATE TABLE ol_new (" + KEY % 8 + ") BTREE")
ok(b, "INSERT INTO ol_new SELECT w_id, d_id, o_id, ol_number, qty FROM ol")
ok(b, "CREATE TABLE ln_note_new (line int64 REFERENCES ol_new, txt varchar(16)) HEAP")
ok(b, "CREATE TABLE reply_new (note int64 REFERENCES ln_note_new, v int64) HEAP")
o_ = {tuple(r[1:]): r[0] for r in rows(b, "SELECT keyidentity, w_id, d_id, o_id, ol_number FROM ol")}
n_ = {tuple(r[1:]): r[0] for r in rows(b, "SELECT keyidentity, w_id, d_id, o_id, ol_number FROM ol_new")}
mv = {o_[k]: n_[k] for k in o_}
for r in rows(b, "SELECT keyidentity, line, txt FROM ln_note ORDER BY keyidentity"):
    ok(b, f"INSERT INTO ln_note_new (keyidentity, line, txt) VALUES ({r[0]}, {mv[r[1]]}, '{r[2]}')")
ok(b, "INSERT INTO reply_new SELECT note, v FROM reply")
show(b, "DROP TABLE reply"); show(b, "DROP TABLE ln_note"); show(b, "DROP TABLE ol"); ok(b, "DROP VIEW olv"); show(b, "DROP TABLE ol")
for x in ("ol", "ln_note", "reply"): ok(b, f"ALTER TABLE {x}_new RENAME TO {x}")
show(b, "CREATE VIEW olv AS SELECT w_id, qty FROM ol")
print("  child joined equal:", sorted(map(tuple, rows(b, CN))) == cn, len(cn), " grandchild joined equal:", sorted(map(tuple, rows(b, GN))) == gn, len(gn))
show(b, "INSERT INTO ol VALUES (1, 16, 70, 1, 1)")
ok(b, "INSERT INTO account VALUES (5000, 'gone')"); ok(b, "DELETE FROM account WHERE id = 5000")
show(b, "INSERT INTO account VALUES (NULL, 'next')")
print("== 4. a bound outgrown, three columns; the statements refused on the way")
show(b, "INSERT INTO order_line VALUES (1, 16, 1, 1)")
show(b, "SELECT * FROM sys.columns WHERE rel_name = 'order_line'")
show(b, "SELECT MAX(d_id) FROM order_line")
ok(b, "CREATE TABLE order_line_new (w_id int32, d_id int32, o_id int64, qty int64, PRIMARY KEY (w_id BITS 12, d_id BITS 8, o_id BITS 30)) BTREE")
show(b, "INSERT INTO order_line_new SELECT w_id, d_id, o_id, qty FROM order_line")
ok(b, "CREATE TABLE note_new (line int64 REFERENCES order_line_new, ship int64 REFERENCES shipment, br int64 REFERENCES branch, acc int64 REFERENCES account, txt varchar(16)) HEAP")
show(b, "INSERT INTO note_new SELECT o.keyidentity, 1, 1, 1, 'x' FROM order_line AS o")
show(b, "INSERT INTO note_new SELECT keyidentity, 1, 1, 1, 'x' FROM order_line")
old = {tuple(r[1:]): r[0] for r in rows(b, "SELECT keyidentity, w_id, d_id, o_id FROM order_line")}
wide = {tuple(r[1:]): r[0] for r in rows(b, "SELECT keyidentity, w_id, d_id, o_id FROM order_line_new")}
move = {old[k]: wide[k] for k in old}
print("  ids moved by the wider bound:", sum(a != c for a, c in move.items()), "of", len(move))
for r in rows(b, "SELECT line, ship, br, acc, txt FROM note"):
    ok(b, f"INSERT INTO note_new VALUES ({move[r[0]]}, {r[1]}, {r[2]}, {r[3]}, '{r[4]}')")
show(b, "SELECT COUNT(*) FROM note"); show(b, "SELECT COUNT(*) FROM note_new")
for q in ("DROP TABLE order_line", "DROP TABLE note", "DROP TABLE order_line", "ALTER TABLE note_new RENAME TO note", "ALTER TABLE order_line_new RENAME TO order_line"): show(b, q)
got = sorted(map(tuple, rows(b, J))); print("  joined rows equal:", got == want, len(got))
show(b, "INSERT INTO order_line VALUES (1, 16, 1, 1)")
show(b, "CREATE INDEX ix_note ON note(line)")
show(b, "ANALYZE SELECT COUNT(*) FROM note WHERE line = 292057776130")
one = rows(b, "SELECT line FROM note")[0][0]
show(b, f"SELECT txt FROM note WHERE line = {one}"); show(b, f"ANALYZE SELECT txt FROM note WHERE line = {one}")
ok(b, "CREATE TABLE g (w int32, o int64, PRIMARY KEY (w BITS 8, o BITS 30)) BTREE"); ok(b, "CREATE TABLE g2 (w int32, o int64, PRIMARY KEY (w BITS 16, o BITS 30)) BTREE")
for g in ("g", "g2"): ok(b, f"INSERT INTO {g} VALUES (7, 12345), (255, 1)")
print("  only the first column widened, ids equal:", rows(b, "SELECT keyidentity FROM g") == rows(b, "SELECT keyidentity FROM g2"))
show(b, "INSERT INTO account VALUES (4503599627370496, 'x')")
show(b, "CREATE TABLE f (a int32, b int32, PRIMARY KEY (a BITS 26, b BITS 26)) BTREE")
show(b, "INSERT INTO f VALUES (67108863, 67108863)")
show(b, "SHOW BUDGET")
print("  btree ORDER BY keyidentity ascending:", (lambda v: v == sorted(v))([int(r[0]) for r in rows(b, "SELECT keyidentity, w_id FROM order_line ORDER BY keyidentity")]))
show(b, "INSERT INTO g (keyidentity, w, o) VALUES (5, 9, 9)")
show(b, "CREATE TABLE h1 (u uuid, t timestamp, d decimal(10,2), k int64, PRIMARY KEY (u, t, d, k)) HEAP")
show(b, "CREATE TABLE h2 (u uuid PRIMARY KEY, v int64)")
show(b, "CREATE VIEW vg AS SELECT w, o FROM g"); show(b, "DROP TABLE g"); show(b, "ALTER TABLE g RENAME TO gg")
show(b, "CREATE TEMPLATE tg (:a int64) AS SELECT o FROM g2 WHERE w = :a; END"); show(b, "CREATE TEMPLATE tg($a int64) AS SELECT o FROM g2 WHERE w = $a AND o = 1; END"); show(b, "DROP TABLE g2")
stop(s, b)
