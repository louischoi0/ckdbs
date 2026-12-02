#!/usr/bin/env python3
# GC-S0 census arithmetic over FN's archived samples.jsonl and out.json (read-only).
import json,glob,os,sys,statistics as st
root=sys.argv[1]
SEG=64*1024*1024
rows=[]
for f in sorted(glob.glob(root+'/s[23]*/*-kds/samples.jsonl')):
    d=os.path.dirname(f); tag=d[len(root)+1:]
    S=[json.loads(l) for l in open(f)]
    o=json.load(open(d+'/out.json'))
    m=[p for p in o['phases'] if p['name']=='mix'][0]
    alone=sum(p['wall_s'] for p in o['phases'] if p['name']!='mix')
    t_mix=o['started_unix']+o['meta']['load_seconds']+alone+0.5
    w=[s for s in S if t_mix+3<=s['t']<=t_mix+m['wall_s']-3]
    a,b=w[0],w[-1]; dt=b['t']-a['t']
    D=lambda k:b[k]-a[k]
    sy=D('wal_syncs'); ops=m['latency']['ops']; tps=m['throughput_ops']
    ev={e['name']:e for e in m['events']}
    cw=ev['commit.wal_flush']; rq=ev.get('sched.run_queue',{'count':0,'total_us':0})
    lag=[s['wal_append_lsn']-s['wal_durable_lsn'] for s in w]
    brate=D('wal_append_lsn')/dt
    # per-second mean cwf wait series
    per=[]
    for x,y in zip(w,w[1:]):
        n=y['cwf_n']-x['cwf_n']
        per.append(((y['cwf_us']-x['cwf_us'])/n if n else 0, y['wal_rolls']-x['wal_rolls'], y['wal_syncs']-x['wal_syncs']))
    rows.append(dict(tag=tag,tps=tps,dt=dt,n=len(w),
        syncs_s=sy/dt, period_us=1e6*dt/sy, tx_sync=tps*dt/sy,
        cwf_mean_us=D('cwf_us')/max(1,D('cwf_n')), cwf_per_s=D('cwf_n')/dt, commits_per_sync=D('cwf_n')/sy,
        waiting=D('cwf_us')/1e6/dt,   # mean commits parked at an instant
        out_cwf_mean=cw['total_us']/cw['count'], out_cwf_n=cw['count'], out_cwf_per_op=cw['total_us']/ops,
        rq_per_op=rq['total_us']/ops, rq_n_per_s=rq['count']/m['wall_s'], rq_mean=rq['total_us']/max(1,rq['count']),
        seg_sync=D('wal_sync_segments')/sy, synced_sync=D('wal_sync_synced')/sy,
        isync_s=D('wal_interval_syncs')/dt,
        gc=D('wal_group_commits'), gb=D('wal_group_batches'),
        gc_per_batch=D('wal_group_commits')/max(1,D('wal_group_batches')), gb_s=D('wal_group_batches')/dt,
        mib_s=brate/1048576, rolls=D('wal_rolls'), roll_every_s=dt/max(1,D('wal_rolls')), seg_fill_s=SEG/brate,
        lag_mean=st.mean(lag), lag_med=st.median(lag), lag_max=max(lag), lag_min=min(lag),
        lag_ms_mean=1e3*st.mean(lag)/brate, lag_ms_med=1e3*st.median(lag)/brate, lag_ms_max=1e3*max(lag)/brate,
        per=per))
def p(title,cols,fmt):
    print('\n'+title); print('| cell | '+' | '.join(cols)+' |'); print('|'+'---|'*(len(cols)+1))
    for r in rows: print('| '+r['tag']+' | '+' | '.join(fmt(r))+' |')
p('T1 sync rate and commit wait (window: mix less 3 s each end)',
  ['window s','tps (out.json)','syncs/s','sync period us','tx/sync','commit waits/s','waits ended a sync','cwf mean us/wait (samples)','cwf mean us/wait (out.json, whole mix)','cwf us/op (out.json)','commits parked at an instant','wait / sync period'],
  lambda r:[f"{r['dt']:.0f}",f"{r['tps']:.0f}",f"{r['syncs_s']:.0f}",f"{r['period_us']:.0f}",f"{r['tx_sync']:.2f}",f"{r['cwf_per_s']:.0f}",f"{r['commits_per_sync']:.2f}",f"{r['cwf_mean_us']:.0f}",f"{r['out_cwf_mean']:.0f}",f"{r['out_cwf_per_op']:.0f}",f"{r['waiting']:.1f}",f"{r['cwf_mean_us']/r['period_us']:.1f}"])
p('T2 segments, interval syncs, core-0 group batches',
  ['live segments a sync','fdatasync a sync','interval sync asks/s','core-0 group commits','core-0 group batches','commits a batch (core 0)','core-0 batches/s'],
  lambda r:[f"{r['seg_sync']:.1f}",f"{r['synced_sync']:.3f}",f"{r['isync_s']:.0f}",str(r['gc']),str(r['gb']),f"{r['gc_per_batch']:.2f}",f"{r['gb_s']:.0f}"])
p('T3 log volume and rolls',
  ['log MiB/s','rolls in window','s a roll','s to fill 64 MiB','roll share of time at 18 ms','at 25 ms'],
  lambda r:[f"{r['mib_s']:.1f}",str(r['rolls']),f"{r['roll_every_s']:.2f}",f"{r['seg_fill_s']:.2f}",f"{100*0.018/r['roll_every_s']:.1f} %",f"{100*0.025/r['roll_every_s']:.1f} %"])
p('T4 durable lag (append_lsn - durable_lsn at the 1 Hz instants) and its age at the log rate',
  ['instants','lag bytes min','median','mean','max','lag age ms median','mean','max','cwf mean ms'],
  lambda r:[str(r['n']),str(r['lag_min']),f"{r['lag_med']:.0f}",f"{r['lag_mean']:.0f}",str(r['lag_max']),f"{r['lag_ms_med']:.2f}",f"{r['lag_ms_mean']:.2f}",f"{r['lag_ms_max']:.2f}",f"{r['cwf_mean_us']/1e3:.2f}"])
p('T5 run queue (out.json mix events)',
  ['sched.run_queue us/op','run-queue waits/s','mean one us'],
  lambda r:[f"{r['rq_per_op']:.0f}",f"{r['rq_n_per_s']:.0f}",f"{r['rq_mean']:.1f}"])
print('\nT6 per-second mean cwf wait (us), seconds with a roll vs without')
for r in rows:
    w_=[x[0] for x in r['per'] if x[1]>0]; wo=[x[0] for x in r['per'] if x[1]==0]
    f=lambda L:(f"n={len(L)} mean={st.mean(L):.0f} min={min(L):.0f} max={max(L):.0f}" if L else 'n=0')
    print(f"{r['tag']}: roll-seconds {f(w_)}; no-roll-seconds {f(wo)}; all-seconds min={min(x[0] for x in r['per']):.0f} max={max(x[0] for x in r['per']):.0f}")
