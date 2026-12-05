import json,glob
for f in sorted(glob.glob('/home/ukjin/workspaces/db-perf-archive/cases/DBC-C02-ICR-PGS-0004/r*/case.json'))+sorted(glob.glob('/home/ukjin/workspaces/db-perf-archive/cases/DBC-C02-ICR-KDS-001[35]/r*/case.json')):
    c=json.load(open(f))
    print(f)
    for r in c.get('reps',[]):
        t=r.get('tx',{}).get('delivery',{})
        inp=r.get('inputs',{}) or {}
        print('  nopm',r.get('throughput',{}).get('nopm'),'deliv commits',t.get('commits'),'p50',t.get('p50_ms'),'p90',t.get('p90_ms'),'mean',t.get('mean_ms'),'queued',inp.get('deliveries_queued'),'run',inp.get('deliveries_run'),'rt90',t.get('rt90_ok'))
