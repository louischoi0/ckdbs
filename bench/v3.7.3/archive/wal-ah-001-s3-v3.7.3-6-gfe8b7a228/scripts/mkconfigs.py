#!/usr/bin/env python3
"""Writes this run's two harness configs from run 5's KDS-v3.7.0-JA (kept outside the tree: it carries Korean text).
JA: the settings of run 5's JA less checkpoint_skip_log_percent, so each binary reads its own default (20 % of a
segment on the base, 1 % of the threshold on the patch). JB: JA with max_wal_size_mb = 1024 and
checkpoint_wal_percent = 1, a threshold of 10.24 MiB - half a second of log at these cells, so a run is asked for by
volume as soon as the last one published."""
import json
R = '/home/ukjin/bench-runs/g1797033636885'
src = json.load(open(R + '/dpa/configs/KDS-v3.7.0-JA.json'))
def fix(o):
    if isinstance(o, str): return o.replace('g1796951689472', 'g1797033636885').replace('G1796951689472', 'G1797033636885')
    if isinstance(o, list): return [fix(x) for x in o]
    if isinstance(o, dict): return {k: fix(v) for k, v in o.items()}
    return o
ja = fix(src)
ja['parameters'] = [p for p in ja['parameters'] if p['name'] != 'checkpoint_skip_log_percent']
json.dump(ja, open(R + '/dpa/configs/KDS-v3.7.0-JA.json', 'w'), ensure_ascii=False, indent=2)
jb = json.loads(json.dumps(ja))
jb['id'] = 'KDS-v3.7.0-JB'
jb['container']['data_dir'] = jb['container']['data_dir'].replace('KDS-v3.7.0-JA', 'KDS-v3.7.0-JB')
jb['parameters'] += [
    {'name': 'max_wal_size_mb', 'value': '1024', 'default': '4096', 'why': 'WAL-AH-001 S3: a size under which one percent is 10.24 MiB'},
    {'name': 'checkpoint_wal_percent', 'value': '1', 'default': '25', 'why': 'WAL-AH-001 S3: a threshold that asks for runs at C01 and C02'},
]
json.dump(jb, open(R + '/dpa/configs/KDS-v3.7.0-JB.json', 'w'), ensure_ascii=False, indent=2)
for c in (ja, jb):
    print(c['id'], c['container']['data_dir'], c.get('base_of'), [(p['name'], p['value']) for p in c['parameters'] if 'wal' in p['name'] or 'skip' in p['name']])
