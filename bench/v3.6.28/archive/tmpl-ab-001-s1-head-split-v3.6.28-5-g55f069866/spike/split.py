import json, glob, statistics, sys
sys.path.insert(0, '/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-tmpl-ab-001/tools')
import gb_s0_premise as gb
out = sys.argv[1]
arms = [a for a in gb.load_arms(out) if a.get("spike")]
CELLS = ["gb_transfer", "gb_trade", "gb_order_entry", "oc_pay", "oc_no_l10_d1", "oc_dl", "oc_dlw1", "oc_sl", "oc_os"]
P = ["call_parse", "call_args", "call_bind_text", "call_bind_kept", "call_bind_lex", "call_lex_once", "call_bind_copy",
     "call_bind_carried", "call_check", "check_cells", "call_carried_lex", "check_text", "check_parse", "check_type", "check_eval"]
print(len(arms), "arms; medians; us a call (share of D)")
res = {}
for name in CELLS:
    per = [gb.per_txn(a, name) for a in arms]
    slots = sorted(set().union(*[set(x) for x in per]))
    call = [s for s in slots if s.startswith("CALL ")][0]
    def med(part):
        v = [x[call][part][0] / 1000.0 for x in per if part in x[call]]
        return statistics.median(v) if v else 0.0
    def cnt(part):
        v = [x[call][part][1] for x in per if part in x[call]]
        return statistics.median(v) if v else 0.0
    d = med("inner_ticks")
    row = {p: med(p) for p in P}
    row["D"] = d
    row["n_bind_kept"] = cnt("call_bind_kept"); row["n_check"] = cnt("call_check")
    res[name] = row
    print(f"{name}: D {d:.2f} | " + ", ".join(f"{p} {row[p]:.3f} ({100*row[p]/d:.1f}%)" for p in P if row[p] > 0)
          + f" | binds/call {row['n_bind_kept']:.1f} checks/call {row['n_check']:.1f}")
json.dump(res, open(out + "/split.json", "w"), indent=1)
