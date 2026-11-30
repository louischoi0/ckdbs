import json
for arm in "AB":
    o = json.load(open("/tmp/fa/core2-%s.json" % arm))
    print(arm, "tries", o["tries"])
    for r in o["res"]:
        d = r["d"]
        print("  ", r["core_before"], r["core_after"], round(r["cpu_us"], 1), round(r["stmts_s"]),
              {k: v for k, v in d.items() if v and ("lookups" in k or "wait" in k)})
