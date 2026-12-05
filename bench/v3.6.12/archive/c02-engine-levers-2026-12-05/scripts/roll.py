import json,sys,re,statistics as st
sys.path.insert(0,'.')
from ev import load
for rep in sys.argv[1:]:
    d,w0,w1,cps,rolls,off,width=load(rep)
    tps=d['series']['tps_1s']
    rows=[]
    for f in rolls:
        s=int(f['start_ns'])/1e9+off-w0
        if not (0<=s<600): continue
        rows.append((s,tps[int(s)],int(f['hold_us']),int(f['sync_gate_us']),int(f['sync_us']),int(f['waited_syncs']),int(f['waited_sync_tail_us']),int(f['header_us']),int(f['dirsync_us']),int(f['rename_us']),int(f['sync_segs'])))
    print('==',rep,len(rows))
    def q(v,p): v=sorted(v); return v[min(len(v)-1,int(len(v)*p))]
    for name,idx in (('hold_us',2),('sync_gate_us',3),('own sync_us',4),('header_us',7),('dirsync_us',8)):
        v=[r[idx] for r in rows]
        print(f'  {name:14s} mean {st.mean(v):8.0f} p50 {q(v,.5):6d} p90 {q(v,.9):6d} p99 {q(v,.99):7d} max {max(v)}')
    # by tps tercile of the second
    rows.sort(key=lambda r:r[1])
    n=len(rows)
    for lab,part in (('slow third',rows[:n//3]),('mid third',rows[n//3:2*n//3]),('fast third',rows[2*n//3:])):
        print('  ',lab,'tps mean',round(st.mean(r[1] for r in part)),'header_us p50',q([r[7] for r in part],.5),'mean',round(st.mean(r[7] for r in part)),'dirsync p50',q([r[8] for r in part],.5),'mean',round(st.mean(r[8] for r in part)),'own sync p50',q([r[4] for r in part if r[4]>0] or [0],.5),'gate mean',round(st.mean(r[3] for r in part)),
              'waited tail/sync mean', round(sum(r[6] for r in part)/max(1,sum(r[5] for r in part))))
    print('  sync_segs last', rows[-1][10], 'max', max(r[10] for r in rows))
