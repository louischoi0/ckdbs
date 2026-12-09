import json
src = json.load(open('dpa/configs/KDS-v3.6.28-ZD.json'))
def mk(cid, port, vals, title):
    d = json.loads(json.dumps(src))
    d['id'] = cid; d['title'] = title
    d.pop('driver_bin', None); d.pop('driver_extra', None)
    d['container']['port'] = port
    d['container']['data_dir'] = '/home/ukjin/bench-runs/g1796799834719/dpa-work/' + cid
    for p in d['parameters']:
        if p['name'] in vals: p['value'] = vals[p['name']]
    json.dump(d, open('dpa/configs/%s.json' % cid, 'w'), indent=1, ensure_ascii=False)
mk('KDS-v3.6.28-SA', 15643, {'leaf_division_cut': 'median', 'wal_sync_gap_us': '0', 'wal_pool_bodies': '4', 'wal_update_delta': 'off'},
   'goal run 2 stock driver: v3.6.28-AB options, binary a79aa0f60, the four goal settings at their defaults')
mk('KDS-v3.6.28-SD', 15644, {'leaf_division_cut': 'run', 'wal_sync_gap_us': '800', 'wal_pool_bodies': '16', 'wal_update_delta': 'on'},
   'goal run 2 stock driver: SA + leaf_division_cut run, wal_sync_gap_us 800, wal_pool_bodies 16, wal_update_delta on')
