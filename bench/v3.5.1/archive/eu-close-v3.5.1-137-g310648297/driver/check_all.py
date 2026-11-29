import json, os, sys
R = sys.argv[1]
tot = bad = runs = 0
badl = []
for d in sorted(os.listdir(R)):
    p = f"{R}/{d}/out.json"
    if not os.path.exists(p):
        badl.append(d + " no out.json"); continue
    runs += 1
    j = json.load(open(p))
    for c in j["checks"]:
        tot += 1
        if not c["ok"]:
            bad += 1; badl.append(f"{d}: {c['name']}")
    rc = open(f"{R}/{d}/rc").read().strip()
    if not rc.startswith("rc 0"):
        badl.append(f"{d}: {rc}")
    # refusals / errors
    for ph in j["phases"]:
        e = ph.get("errors") or ph["latency"].get("errors") if isinstance(ph.get("latency"), dict) else None
print(f"runs {runs}, checks {tot}, failed {bad}, other problems {badl}")
