#!/usr/bin/env python3
"""Reads every rep under the given run dirs and prints one block a cell. usage: cells.py <run_dir>... [--json out]"""
import json, sys, glob, os
from collections import defaultdict
def spans(rows):
    a = defaultdict(lambda: [0, 0])
    for r in rows:
        if r[0] is None: continue  # the merged core row
        a[r[1]][0] += r[2] or 0; a[r[1]][1] += r[3] or 0
    return a
def cell(p):
    dr = json.load(open(p + '/driver.json')); d = json.load(open(p + '/collect.json'))
    win = dr['measure_s']; tpm = dr['throughput']['tpm']; tps = tpm / 60
    o0, o1 = d['os_start'], d['os_end']
    dd = {k: o1['disk'][k] - o0['disk'][k] for k in o1['disk']}
    out = {'cell': '/'.join(p.split('/')[-3:]), 'tpm': tpm, 'nopm': dr['throughput']['nopm'], 'tps': round(tps, 1), 'window_s': win,
           'aborts': dr['aborts'], 'failed': dr['failed'],
           'write_mib_s': round(dd['write_sectors'] * 512 / win / 2**20, 1), 'kb_commit': round(dd['write_sectors'] * 512 / win / tps / 1e3, 1),
           'read_mib_s': round(dd['read_sectors'] * 512 / win / 2**20, 1), 'dev_write_ms': round(dd['write_ms'] / max(dd['writes'], 1), 2),
           'cpu_s': round((o1['cpu']['usage_usec'] - o0['cpu']['usage_usec']) / 1e6), 'io_full_s': round((o1['pressure']['io']['full'] - o0['pressure']['io']['full']) / 1e6),
           'tx': {k: [v['p50_ms'], v['p90_ms'] if 'p90_ms' in v else None, v['p99_ms'], v.get('p999_ms', v.get('p99_9_ms'))] for k, v in dr['tx'].items()}}
    try:
        out['checks'] = json.load(open(p + '/checks.json'))
    except Exception: pass
    if d.get('engine') == 'kds':
        s, e = d['engine_start'], d['engine_end']
        a0, a1 = spans(s['commit_wait_spans']), spans(e['commit_wait_spans'])
        n = a1['commits'][0] - a0['commits'][0] or (a1['w4_sync'][0] - a0['w4_sync'][0])
        sp = {}
        for k in ('w3_sync_wait', 'w4_sync', 'w3_beside_data', 'w4_beside_data', 'w5_resume', 'roll_overlapped'):
            c = a1[k][0] - a0[k][0]; t = a1[k][1] - a0[k][1]
            sp[k] = {'n': c, 'total_s': round(t / 1e6, 1), 'us_per_commit': round(t / max(a1['w4_sync'][0] - a0['w4_sync'][0], 1), 1)}
        out['spans'] = sp
        m1 = {(r[0], r[1]): r[2] for r in e['meta']}; m0 = {(r[0], r[1]): r[2] for r in s['meta']}
        def dm(a, b):
            try: return int(m1[(a, b)]) - int(m0.get((a, b), 0))
            except Exception: return None
        out['meta'] = {k: dm(a, k) for a, k in (('wal', 'wal_append_lsn'), ('wal', 'wal_packed_image_bytes'), ('wal', 'wal_packed_image_records'), ('wal', 'wal_packed_row_bytes'),
                                               ('wal', 'wal_packed_split_bytes'), ('pool', 'pool_misses'), ('pool', 'pool_fetch_image_bytes'), ('pool', 'pool_fetch_images'),
                                               ('checkpoints', 'checkpoints_recorded'), ('wal', 'wal_rolls'), ('wal', 'wal_pool_built'), ('wal', 'wal_pool_read'))}
        if out['meta']['wal_append_lsn']: out['log_kb_commit'] = round(out['meta']['wal_append_lsn'] / win / tps / 1e3, 2)
        w0 = defaultdict(lambda: [0, 0]); w1 = defaultdict(lambda: [0, 0])
        for src, dst in ((s['wait_stats'], w0), (e['wait_stats'], w1)):
            cores = {r[0] for r in src}
            for r in src:
                if r[0] is None: continue
                dst[r[1]][0] += r[3]; dst[r[1]][1] += r[4]
        out['waits_us_per_tx'] = {k: round((w1[k][1] - w0[k][1]) / (tps * win), 1) for k in w1 if (w1[k][1] - w0[k][1]) / (tps * win) >= 5 and not k.startswith('idle')}
        out['wait_core_ids'] = sorted({str(r[0]) for r in e['wait_stats']})[:12]
    return out
if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    res = []
    for rd in args:
        for p in sorted(glob.glob(rd + '/DBC*/rep*')):
            if 'discard' in p or not os.path.exists(p + '/driver.json'): continue
            try: res.append(cell(p))
            except Exception as ex: print('ERR', p, repr(ex))
    for r in res:
        print(json.dumps(r, ensure_ascii=False))
