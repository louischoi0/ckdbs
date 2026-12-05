import json
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for x in json.load(open(R+'rep1/settings.json')): print(x['name'],'=',x['setting'],'|',x['source'])
print(open('/home/ukjin/workspaces/db-perf-archive/configs/KDS-0015.json').read()[:3000])
