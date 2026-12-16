import sys,json,subprocess
for l in subprocess.run([sys.executable,'cells.py',*sys.argv[1:]],capture_output=True,text=True).stdout.splitlines():
  try: d=json.loads(l)
  except Exception: print(l[:200]); continue
  t=d['tx']; print(d['cell'][:15],'NOPM %.0f'%d['nopm'],'KB/tx',d['kb_commit'],'log',d.get('log_kb_commit'),'MiB/s',d['write_mib_s'],'flushwait',d['waits_us_per_tx'].get('commit.wal_flush'),{k[:2]+k[-5:]:v['us_per_commit'] for k,v in d['spans'].items()},'built',d['meta']['wal_pool_built'],'/',d['meta']['wal_rolls'],'| p50/p99/p999 NO %s PAY %s OS %s DL %s SL %s'%tuple('/'.join(str(round(x,1)) for x in (t[k][0],t[k][2],t[k][3] or 0)) for k in ('new_order','payment','order_status','delivery','stock_level')),'ok' if all(c['ok'] for c in d['checks']) else 'CHECKS FAIL','ab',sum(d['aborts'].values()),'f',d['failed'])
