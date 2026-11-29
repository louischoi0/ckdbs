import json,glob,statistics as S
RUNS='/home/ukjin/bench-runs/et/s2/runs'
for cellname in ('idle','after-load','recycled'):
    for v in ('old','new'):
        cs=[]
        for t in sorted(glob.glob(f'{RUNS}/F-eg-{v}-r?')):
            J=json.load(open(t+'/eg.json'))
            cs+= [c for c in J['cells'] if c['cell']==cellname]
        g=lambda k:[c[k] for c in cs]
        m=S.median(g('mean_us'))
        print(cellname,v,'n',len(cs),'mean med %.1f (%s) spread %.0f%%'%(m,[round(x,1) for x in g('mean_us')],(max(g('mean_us'))-min(g('mean_us')))/m*100),'p0 %.1f p25 %.1f p50 %.1f(%s) p95 %.1f p99 %.1f'%(S.median(g('p0_us')),S.median(g('p25_us')),S.median(g('p50_us')),[round(x,1) for x in g('p50_us')],S.median(g('p95_us')),S.median(g('p99_us'))),
          'live',[(c['before']['live_segments'],c['after']['live_segments']) for c in cs],'syncs/op',[c['d_wal_syncs']/c['ops'] for c in cs][:1],'B/op %.0f'%S.median(g('wal_bytes_per_op')),'cpu %.1f'%S.median(g('server_cpu_us_per_op')),
          'seg/sync',[round(c['d_wal_sync_segments']/c['d_wal_syncs'],2) for c in cs if 'd_wal_sync_segments' in c] )
