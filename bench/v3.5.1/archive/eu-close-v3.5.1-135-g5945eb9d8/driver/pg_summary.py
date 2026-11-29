import json, sys
R = sys.argv[1]
j = json.load(open(f"{R}/pg_s5/out.json"))
print("meta keys", list(j["meta"].keys()))
print("mix meta", j["meta"]["mix"])
for p in j["phases"]:
    if p["name"] == "mix":
        print({k: v for k, v in p.items() if k != "latency"})
        print(p["latency"])
print([(c["name"], c["ok"]) for c in j["checks"]])
j = json.load(open(f"{R}/pg_s1/out.json"))
for p in j["phases"]:
    L = p["latency"]
    print(p["name"], L["ops"], round(L["p0_us"], 1), round(L["p25_us"], 1), round(L["p50_us"], 1), round(L["p95_us"], 1), round(L["p99_us"], 1))
print([(c["name"], c["ok"]) for c in j["checks"]])
