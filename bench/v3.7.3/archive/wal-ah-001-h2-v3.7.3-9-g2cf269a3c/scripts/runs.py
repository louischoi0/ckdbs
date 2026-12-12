#!/usr/bin/env python3
"""usage: runs.py [cells.txt] - per cell listed in cells.txt: throughput, each type's percentiles, and the checkpoint
runs of the measured window read from the rep's engine.log `[checkpoint] run:` lines.
A run's unix time is its monotonic start_ns/end_ns plus the median (log second - end_ns) offset + 0.5 s (the log's
prefix is whole seconds), as census/census.py does. Inside-a-run figures use runs wholly inside the window; the
outside rate prorates every run's commits by its overlap with the window."""
import json, re, sys, glob, os, statistics as st
R = '/home/ukjin/bench-runs/g1797039999921'
sys.path.insert(0, R)
import cells

def pct(v, p):
    if not v: return float('nan')
    s = sorted(v); return s[min(len(s) - 1, max(0, round(p / 100 * (len(s) - 1))))]

def parse(path):
    runs = []
    for line in open(path, errors='replace'):
        if '[checkpoint] run:' not in line: continue
        d = {k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)}
        try: d['log_s'] = int(line.split()[0])
        except Exception: d['log_s'] = None
        runs.append(d)
    return runs

def one(case, arm, rundir):
    reps = sorted(glob.glob(rundir + '/' + case + '/rep*'))
    reps = [p for p in reps if os.path.exists(p + '/driver.json')]
    if not reps: return {'case': case, 'arm': arm, 'dir': rundir, 'err': 'no rep with driver.json'}
    p = reps[-1]
    o = cells.cell(p)
    dj = json.load(open(p + '/driver.json')); w = dj['window']
    ws, we = w['start_unix_ns'] / 1e9, w['end_unix_ns'] / 1e9
    out = {'case': case[:5], 'arm': arm, 'stamp': rundir[-21:-6], 'tps': o['tps'], 'nopm': round(o['nopm']), 'failed': o['failed'],
           'aborts': sum(o['aborts'].values()) if isinstance(o['aborts'], dict) else o['aborts'],
           'checks_ok': all(c['ok'] for c in o['checks']) if o.get('checks') else None,
           'cpu_us_tx': round(o['cpu_s'] * 1e6 / (o['tps'] * o['window_s'])), 'dev_write_ms': o['dev_write_ms'],
           'write_mib_s': o['write_mib_s'], 'log_kb_commit': o.get('log_kb_commit'),
           'sync_wait_us_commit': o.get('spans', {}).get('w3_sync_wait', {}).get('us_per_commit'),
           'w4_sync_us_commit': o.get('spans', {}).get('w4_sync', {}).get('us_per_commit'),
           'tx': o['tx'], 'waits_us_per_tx': o.get('waits_us_per_tx'),
           'log_mb': round((o.get('meta', {}).get('wal_append_lsn') or 0) / 1e6), 'image_mb': round((o.get('meta', {}).get('wal_packed_image_bytes') or 0) / 1e6),
           'image_records': o.get('meta', {}).get('wal_packed_image_records'), 'checkpoints': o.get('meta', {}).get('checkpoints_recorded')}
    try:
        hl = json.load(open(p + '/host_load.json')); out['device_probe'] = hl.get('device_probe')
    except Exception: pass
    logs = glob.glob(p + '/engine.log') + glob.glob(p + '/*/engine.log')
    if not logs: out['runs_err'] = 'no engine.log'; return out
    runs = [r for r in parse(logs[0]) if r.get('log_s') is not None]
    if not runs: out['runs_err'] = 'no run lines'; return out
    off = st.median(r['log_s'] - r['end_ns'] / 1e9 for r in runs) + 0.5
    for r in runs: r['su'] = r['start_ns'] / 1e9 + off; r['eu'] = r['end_ns'] / 1e9 + off
    runs.sort(key=lambda r: r['start_ns'])
    inw = [r for r in runs if r['completed'] == 1 and r['su'] >= ws and r['eu'] <= we]
    ov = [(r, max(0.0, min(r['eu'], we) - max(r['su'], ws))) for r in runs]
    ov = [(r, t) for r, t in ov if t > 0]
    d = json.load(open(p + '/collect.json'))
    a0, a1 = cells.spans(d['engine_start']['commit_wait_spans']), cells.spans(d['engine_end']['commit_wait_spans'])
    commits = a1['commits'][0] - a0['commits'][0]
    in_t = sum(t for _, t in ov); in_c = sum(r['commits'] * t / max(1e-9, r['eu'] - r['su']) for r, t in ov)
    wall = [r['wall_us'] / 1000 for r in inw]
    startsw = [r for r in runs if ws <= r['su'] <= we]
    gaps = [(b['start_ns'] - a['start_ns']) / 1e9 for a, b in zip(startsw, startsw[1:])]
    sb = sum(r['log_syncs_beside_data'] for r in inw); sbu = sum(r['log_sync_beside_data_us'] for r in inw)
    cin = sum(r['commits'] for r in inw); tin = sum(r['wall_us'] for r in inw) / 1e6
    # Every run that overlaps the window, its boundary runs included (run 5 counted only the runs wholly inside).
    ovr = [r for r, _ in ov]
    ogaps = [(b['start_ns'] - a['start_ns']) / 1e9 for a, b in zip(ovr, ovr[1:])]
    oends = [(b['start_ns'] - a['end_ns']) / 1e9 for a, b in zip(ovr, ovr[1:])]
    lg = [(b['start_ns'] - a['end_ns'], b) for a, b in zip(ovr, ovr[1:])]
    out['runs_overlapping'] = {
        'n': len(ovr), 'completed': sum(r['completed'] for r in ovr), 'by_volume': sum(r.get('by_volume', 0) for r in ovr),
        'wall_ms_max': round(max((r['wall_us'] / 1000 for r in ovr), default=0)),
        'over_15000': sum(r['wall_us'] > 15_000_000 for r in ovr), 'over_13500': sum(r['wall_us'] > 13_500_000 for r in ovr),
        'start_gap_s_min_p50_max': [round(min(ogaps), 2), round(pct(ogaps, 50), 2), round(max(ogaps), 2)] if ogaps else None,
        'end_to_start_s_min_p50_max': [round(min(oends), 2), round(pct(oends, 50), 2), round(max(oends), 2)] if oends else None,
        'lost_ticks': sum(g > 22.5 for g in ogaps),
        'log_since_newest_mib_p50_max': [round(pct([r.get('log_since_newest_mark', 0) for r in ovr], 50) / 2**20, 1), round(max((r.get('log_since_newest_mark', 0) for r in ovr), default=0) / 2**20, 1)],
        'log_since_oldest_mib_p50_max': [round(pct([r.get('log_since_oldest_mark', 0) for r in ovr], 50) / 2**20, 1), round(max((r.get('log_since_oldest_mark', 0) for r in ovr), default=0) / 2**20, 1)],
        'cores': sorted({r['core'] for r in ovr}),
    }
    out['runs'] = {
        'in_window': len(inw), 'started_in_window': len(startsw),
        'wall_ms_min_p50_p90_max': [round(min(wall)), round(pct(wall, 50)), round(pct(wall, 90)), round(max(wall))] if wall else None,
        'over_13500': sum(x > 13500 for x in wall), 'over_15000': sum(x > 15000 for x in wall),
        'start_gap_s_min_p50_max': [round(min(gaps), 2), round(pct(gaps, 50), 2), round(max(gaps), 2)] if gaps else None,
        'lost_ticks': sum(g > 22.5 for g in gaps),
        'pages_p50': pct([r['pages'] for r in inw], 50), 'steps_p50': pct([r['steps'] for r in inw], 50),
        'publish_pages_p50_max': [pct([r.get('publish_pages', -1) for r in inw], 50), max([r.get('publish_pages', -1) for r in inw], default=None)],
        'publish_left_p50': pct([r['publish_left'] for r in inw], 50),
        'pace_share_p50': round(100 * pct([r['pace_park_us'] / r['wall_us'] for r in inw], 50), 1) if inw else None,
        'log_park_share_p50': round(100 * pct([r['log_park_us'] / r['wall_us'] for r in inw], 50), 1) if inw else None,
        'gate_parks_p50': pct([r['gate_parks'] for r in inw], 50),
        'log_park_ms_a_gate_park': round(sum(r['log_park_us'] for r in inw) / max(1, sum(r['gate_parks'] + r['end_parks'] for r in inw)) / 1000, 2),
        'pace_parks_p50': pct([r['pace_parks'] for r in inw], 50),
        'data_park_ms_p50_max': [round(pct([r['data_park_us'] / 1000 for r in inw], 50)), round(max([r['data_park_us'] / 1000 for r in inw], default=0))],
        'log_sync_beside_data_ms': round(sbu / max(sb, 1) / 1000, 2), 'log_syncs_beside_data_per_run': round(sb / max(len(inw), 1)),
        'commit_sync_ms_in_run': round(sum(r['commit_sync_us'] for r in inw) / max(cin, 1) / 1000, 2),
        'window_in_run_pct': round(100 * in_t / (we - ws), 1),
        'commits_s_in_run': round(cin / tin) if tin else None,
        'commits_s_outside': round((commits - in_c) / max(1e-9, (we - ws) - in_t)) if (we - ws) - in_t > 1 else None,
        'commits_s_window': round(commits / (we - ws)),
    }
    return out

if __name__ == '__main__':
    for line in open(sys.argv[1] if len(sys.argv) > 1 else R + '/cells.txt'):
        if not line.strip(): continue
        case, arm, rundir = line.split()
        try: print(json.dumps(one(case, arm, rundir), ensure_ascii=False))
        except Exception as ex: print('ERR', case, arm, rundir, repr(ex))
