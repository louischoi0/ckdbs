import sys,json,glob,subprocess,os
R=os.path.expanduser('~/bench-runs/g1796875733972')
out=subprocess.run(['python3',R+'/cells.py']+sorted(glob.glob(R+'/dpa-runs/*')),capture_output=True,text=True).stdout
for l in out.splitlines():
    try: r=json.loads(l)
    except Exception: print(l[:300]); continue
    sp={k:v['us_per_commit'] for k,v in r.get('spans',{}).items()}
    print(r['cell'].replace('-smoke','').replace('/rep1',''), 'TPS',r['tps'],'NOPM',round(r['nopm']),'devKB/c',r['kb_commit'],'MiB/s',r['write_mib_s'],'logKB/c',r.get('log_kb_commit'),'cpu_s',r['cpu_s'],'w3+w4',round(sp.get('w3_sync_wait',0)+sp.get('w4_sync',0)),'fail',r['failed'],'ab',sum(r['aborts'].values()),'chk',all(c['ok'] for c in r.get('checks',[])) if r.get('checks') else None)
    print('   p50/p90/p99/p999', {k:v for k,v in r['tx'].items() if k in('new_order','payment')})
    print('   meta',{k:r['meta'].get(k) for k in ('checkpoints_recorded','wal_rolls','wal_pool_built','pool_fetch_image_bytes','pool_misses')}, 'waits',r.get('waits_us_per_tx'))
