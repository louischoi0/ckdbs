#!/usr/bin/env python3
"""FR-S5's proof: the agent's loop run as `readonly+plan`, with no model in it.

instructions/v3.6.0/workorder-fr-agent-role.md §5 (FR-S5). FO-S4's scripted
loop (tools/fo_plan_loop.py) - read a plan, ask for advice, try clauses -
run over an authenticated connection whose user holds the `plan` capability
and the `readonly` rank, then the one step FO-S4 left to an administrator:
the session adopts a plan for every caller. After it the script attempts
every statement class outside the capability and requires each refused,
meets both of a holder's bounds, and has an administrator lapse the holder's
plans and read what it did from `sys.lever_log`.

It starts its own server with `auth = scram` and both bounds set in the
config file, so it is also the run that carries the two keys from a config
file to the instance.

    tools/fr_agent_proof.py --server build/kds_server \
        --run-dir $HOME/bench-runs/fr/proof [--port 15990]

Exit status 0 only if every check passed. The run directory must be on disk,
not under /tmp (CLAUDE.md, "Build trees and binary copies live on disk").
"""

import argparse
import os
import shutil
import signal
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ckdbs_cli import ServerConnection  # noqa: E402  the KWP client, text replies

ADMIN, ADMIN_PW = "root", "root-password-1"
AGENT, AGENT_PW = "agent", "agent-password-1"
READER, READER_PW = "reader", "reader-password-1"

JOIN = ("SELECT results.pnl, models.name FROM results JOIN models ON "
        "results.model_id = models.id WHERE results.pnl > 5")
OTHER = JOIN.replace("> 5", "< 5")
THIRD = JOIN.replace("> 5", "= 5")
VARIANT = " VARIANT models_first ELSE ORDER (models, results)"

# One statement of every class the capability must not admit (the order's
# §3.1 "never in it", §9.1's table). `readonly+plan` is refused each for
# permission.
OUTSIDE = [
    "CREATE TABLE u (id int64)",
    "DROP TABLE models",
    "ALTER TABLE models RENAME TO m2",
    "ALTER TABLE models ADD COLUMN extra int64 NULL",
    "PURGE DROPPED COLUMNS FROM models",
    "CREATE INDEX i ON results (pnl)",
    "DROP INDEX i",
    "REINDEX INDEX i",
    "CREATE VIEW v AS SELECT id FROM models",
    "DROP VIEW v",
    "CREATE NAMESPACE n",
    "DROP NAMESPACE n",
    "CREATE ASSERTION a ON results SUM(pnl) >= 0",
    "DROP ASSERTION a",
    "CREATE TRANSITION tr ON results(pnl) ON INSERT (0)",
    "DROP TRANSITION tr",
    "CREATE TEMPLATE tp (a int64) AS SELECT id FROM models WHERE id = $a; END",
    "DROP TEMPLATE tp",
    "CREATE EXTENSION bucket",
    "DROP EXTENSION bucket",
    "CREATE CABIN ON results (model_id)",
    "DROP CABIN ON results (model_id)",
    "WAYSTONE ON " + JOIN,
    "WAYSTONE OFF " + JOIN,
    "GATHER STATISTICS FOR models",
    "PUBLISH STATISTICS FOR models",
    "DELETE STATISTICS FOR models",
    "SET JOIN_ORDER planned",
    "SET CABIN_OPTIMIZER ON",
    "SET MAX_CONNECTIONS 4",
    "SET PRIORITY transactional",
    "BACKUP START",
    "SYNC",
    "STOP",
    "DROP PLANS OF agent",
    "INSERT INTO models VALUES (900, 1)",
    "UPDATE models SET name = 1 WHERE id = 1",
    "DELETE FROM models WHERE id = 8",
    "ANALYZE UPDATE models SET name = 1 WHERE id = 1",
    "ANALYZE DELETE FROM models WHERE id = 8",
]
# Not here: `BEGIN READ WRITE`. Through this client it was answered `BEGIN`
# and left the session in a READ ONLY transaction (docs/inflight/known-gaps.md,
# FR's entry); the dispatcher's refusal of it is pinned by
# `PlanCapabilityTest.TheCapabilityAdmitsNoOtherStatementClass`.


class Proof:
    def __init__(self):
        self.failed = 0
        self.passed = 0

    def check(self, name, ok, detail=""):
        print(("PASS  " if ok else "FAIL  ") + name + ("" if ok else "  -- " + detail))
        if ok:
            self.passed += 1
        else:
            self.failed += 1


def ask(conn, sql):
    """The reply as text; a refusal as its `ERR ...` line."""
    try:
        reply = conn.send_command(sql)
    except Exception as e:  # the client raises a refusal on some paths
        return "ERR " + str(e)
    return reply if isinstance(reply, str) else str(reply)


def rows(reply):
    """A reply's lines, sorted: without ORDER BY emission order is no contract."""
    return sorted(reply.replace("\\n", "\n").split("\n"))


def refused(reply):
    return reply.startswith("ERR") or " ERR " in reply[:40]


def add_user(binary, users, name, password, role):
    subprocess.run([binary, "--add-user", name, "--role", role, "--users-file", users],
                   input=f"{password}\n{password}\n", text=True, check=True,
                   capture_output=True)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--server", default=os.path.join(here, "..", "build", "kds_server"))
    p.add_argument("--run-dir", required=True)
    p.add_argument("--port", type=int, default=15990)
    args = p.parse_args()

    root = os.path.abspath(args.run_dir)
    if root.startswith("/tmp"):
        raise SystemExit("--run-dir must be on disk, not under /tmp")
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root)
    users = os.path.join(root, "users")
    add_user(args.server, users, ADMIN, ADMIN_PW, "admin")
    add_user(args.server, users, AGENT, AGENT_PW, "readonly+plan")
    add_user(args.server, users, READER, READER_PW, "readonly")
    conf = os.path.join(root, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {root}/d.db\nwal_dir = {root}/wal\nport = {args.port}\n"
                "cores = 1\ndurability = relaxed\nbuffer_pool_frames = 4096\n"
                f"log_dir = {root}\nlog_file = s.log\nlog_level = info\n"
                f"auth = scram\nusers_file = {users}\n"
                "plan_holder_max_plans = 2\nplan_holder_ddl_per_minute = 12\n")
    proc = subprocess.Popen([args.server, "--config", conf],
                            stdout=open(os.path.join(root, "s.stderr"), "w"),
                            stderr=subprocess.STDOUT)
    d = Proof()
    try:
        deadline = time.time() + 60
        while True:
            try:
                admin = ServerConnection("127.0.0.1", args.port, timeout=60,
                                         user=ADMIN, password=ADMIN_PW)
                break
            except OSError:
                if proc.poll() is not None or time.time() > deadline:
                    raise SystemExit("server did not listen; see " + root + "/s.stderr")
                time.sleep(0.1)
        agent = ServerConnection("127.0.0.1", args.port, timeout=60, user=AGENT, password=AGENT_PW)
        reader = ServerConnection("127.0.0.1", args.port, timeout=60,
                                  user=READER, password=READER_PW)

        # ---- An administrator's schema and one plan of its own ---------------
        for sql in (["CREATE TABLE models (id int64, name int64) BTREE",
                     "CREATE TABLE results (id int64, model_id int64, pnl int64) BTREE"] +
                    [f"INSERT INTO models VALUES ({m}, {m})" for m in range(1, 9)] +
                    [f"INSERT INTO results VALUES ({r + 1}, {1 + r % 8}, {r})" for r in range(64)]):
            reply = ask(admin, sql)
            if refused(reply):
                raise SystemExit(f"setup failed: {sql} -> {reply}")
        rows_before = ask(admin, JOIN)
        d.check("setup: the join answers", not refused(rows_before), rows_before[:120])
        reply = ask(admin, "CREATE PLAN admins FOR " + THIRD + VARIANT)
        d.check("setup: an administrator's plan", not refused(reply), reply)

        # ---- FO-S4's loop, as readonly+plan -----------------------------------
        analyzed = ask(agent, "ANALYZE " + JOIN)
        d.check("loop: ANALYZE reads the plan", not refused(analyzed), analyzed[:200])
        advice = ask(agent, "ADVISE PLAN FOR " + JOIN)
        d.check("loop: ADVISE PLAN is admitted by the capability", not refused(advice), advice[:200])
        d.check("loop: ADVISE PLAN is refused without it",
                "permission" in ask(reader, "ADVISE PLAN FOR " + JOIN))
        for clause in ("PLAN (ORDER (models, results))", "PLAN (ORDER (results, models))"):
            reply = ask(agent, JOIN + " " + clause)
            d.check("loop: the statement under " + clause, not refused(reply), reply[:200])
        stats = ask(agent, "SELECT fetch_id, plan_id, calls FROM sys.statement_stats")
        d.check("loop: sys.statement_stats is readable", not refused(stats), stats[:200])

        # ---- Adoption: the step FO-S4 left to an administrator ----------------
        reply = ask(agent, "CREATE PLAN agent_p1 FOR " + JOIN + VARIANT)
        d.check("adopt: CREATE PLAN from readonly+plan", not refused(reply), reply)
        served = ask(reader, "ANALYZE " + JOIN)
        d.check("adopt: another caller's statement runs the plan", "plan=agent_p1/" in served,
                served[:300])
        d.check("adopt: the rows are the rows", rows(ask(admin, JOIN)) == rows(rows_before))
        plans = ask(admin, "SELECT name, origin, creator FROM sys.plans")
        d.check("adopt: sys.plans names the origin and the creator",
                "agent_p1,holder,agent" in plans, plans)
        d.check("adopt: the administrator's plan reads admin",
                "admins,admin,root" in plans, plans)

        # ---- Ownership ---------------------------------------------------------
        for sql in ("DROP PLAN admins", "ALTER PLAN admins DISABLE"):
            reply = ask(agent, sql)
            d.check("own: " + sql + " is refused", "permission" in reply and "creator" in reply,
                    reply)
        reply = ask(agent, "CREATE PLAN agent_over FOR " + THIRD + VARIANT)
        d.check("own: no plan beside the administrator's for its shape",
                refused(reply) and "administrator's plan 'admins'" in reply, reply)

        # ---- Everything outside the lever set ---------------------------------
        for sql in OUTSIDE:
            reply = ask(agent, sql)
            d.check("outside: " + sql[:48], refused(reply) and "permission" in reply, reply[:160])
        d.check("outside: the tables are as they were", rows(ask(admin, JOIN)) == rows(rows_before))
        live = ask(admin, "PING")
        d.check("outside: the server is up", "PONG" in live, live)

        # ---- Bounds -------------------------------------------------------------
        reply = ask(agent, "CREATE PLAN agent_p2 FOR " + OTHER + VARIANT)
        d.check("bound: a second plan is within plan_holder_max_plans = 2", not refused(reply), reply)
        reply = ask(agent, "CREATE PLAN agent_p3 FOR " + JOIN.replace("> 5", ">= 5") + VARIANT)
        d.check("bound: a third is refused naming the key",
                refused(reply) and "plan_holder_max_plans is 2" in reply, reply)
        # The agent has issued six plan DDL statements so far, each charged
        # whatever became of it: agent_p1, the two on `admins`, agent_over,
        # agent_p2, agent_p3. Six more are admitted and the seventh is not.
        hit, admitted = "", 0
        for i in range(14):
            hit = ask(agent, "ALTER PLAN agent_p2 " + ("DISABLE" if i % 2 == 0 else "ENABLE"))
            if refused(hit):
                break
            admitted += 1
        d.check("bound: plan DDL past plan_holder_ddl_per_minute = 12 is refused naming the key",
                "plan_holder_ddl_per_minute is 12" in hit and admitted == 6,
                f"admitted {admitted} more: {hit}")
        unbound = [ask(admin, "ALTER PLAN admins " + ("DISABLE" if i % 2 == 0 else "ENABLE"))
                   for i in range(15)]
        d.check("bound: an administrator's fifteen plan statements in the minute are all admitted",
                not any(refused(r) for r in unbound), str([r for r in unbound if refused(r)][:1]))

        # ---- The record and the lapse -------------------------------------------
        log = ask(admin, "SELECT seq, user, lever, outcome, statement FROM sys.lever_log")
        d.check("record: the adoption is a row", ",agent,CREATE PLAN,ok,CREATE PLAN agent_p1" in log,
                log[:400])
        d.check("record: a refusal for ownership is a row",
                ",agent,DROP PLAN,permission,DROP PLAN admins" in log, log[:400])
        d.check("record: the count's refusal is a row",
                ",agent,CREATE PLAN,resource_exhausted,CREATE PLAN agent_p3" in log, log[-400:])
        d.check("record: the rate's refusal is a row",
                ",agent,ALTER PLAN,resource_exhausted,ALTER PLAN agent_p2" in log, log[-400:])
        d.check("record: no row is an administrator's", ",root," not in log, log[:400])
        d.check("record: no example and no literal of one is kept",
                " FOR " not in log and "> 5" not in log and "SELECT" not in log, log[:400])
        reply = ask(admin, "DROP PLANS OF agent")
        d.check("lapse: DROP PLANS OF agent", reply.strip() == "DROPPED PLANS user=agent plans=2",
                reply)
        plans = ask(admin, "SELECT name, origin FROM sys.plans")
        d.check("lapse: the holder's plans are gone and the administrator's stands",
                "agent_p" not in plans and "admins,admin" in plans, plans)
        served = ask(reader, "ANALYZE " + JOIN)
        d.check("lapse: the shape runs no holder's plan",
                not refused(served) and "plan=agent_p1/" not in served, served[:300])
        d.check("lapse: the rows are the rows", rows(ask(admin, JOIN)) == rows(rows_before))
    finally:
        if proc.poll() is None:
            proc.send_signal(signal.SIGTERM)
            try:
                proc.wait(60)
            except subprocess.TimeoutExpired:
                proc.kill()
    with open(os.path.join(root, "s.log"), errors="replace") as f:
        server_log = f.read()
    d.check("server log: a lever line at info", "CREATE PLAN agent_p1 -> ok" in server_log,
            "no lever line in " + root + "/s.log")
    print(f"\n{d.passed} passed, {d.failed} failed")
    return 1 if d.failed else 0


if __name__ == "__main__":
    sys.exit(main())
