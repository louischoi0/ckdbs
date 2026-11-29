import json,sys,os,glob,statistics as S
RUNS='/home/ukjin/bench-runs/et/s2/runs'
def load(tag):
    d=f'{RUNS}/{tag}'
    if not os.path.exists(d+'/s5.json') : return None
    J=json.load(open(d+'/s5.json'))
    try: r=json.load(open(d+'/run.json'))
    except OSError: r=None
    out={}
    snaps=r['snaps'] if r else []
    pts=[(s,m) for s,m in snaps if s.endswith(tuple(p['name'] for p in J['phases'])) and 'wal_syncs' in m]
    names=[s.split()[-1] for s,m in pts]
    for p in J['phases']:
        n=p['latency']['ops']; ev={e['name']:e for e in p['events']}; wf=ev.get('commit.wal_flush')
        o={'ops':n,'tps':p['throughput_ops'],'mean':p['latency']['mean_us'],'p0':p['latency']['p0_us'],'p25':p['latency']['p25_us'],'p50':p['latency']['p50_us'],'p95':p['latency']['p95_us'],'p99':p['latency']['p99_us'],
           'wf_commit':(wf['total_us']/n if wf else 0.0),'wf_count':(wf['count'] if wf else 0),'wf_flush':(wf['total_us']/wf['count'] if wf and wf['count'] else 0.0),
           'bd':p['breakdown'],'srvcpu':p.get('server_cpu_us_per_op')}
        if r and p['name'] in names:
            i=names.index(p['name']); a=pts[i][1]; b=pts[i+1][1] if i+1<len(pts) else r['final']
            if 'wal_syncs' in b:
                o['d_syncs']=b['wal_syncs']-a['wal_syncs']
                if 'wal_sync_segments' in a:
                    o['d_seg']=b['wal_sync_segments']-a['wal_sync_segments']; o['d_synced']=b['wal_sync_synced']-a['wal_sync_synced']
                o['live']=(a['live'],b['live']); o['bytes']=(b['wal_append_lsn']-a['wal_append_lsn'])/n
        out[p['name']]=o
    out['_load']=r['load'] if r else None
    return out
def med(x): return S.median(x)
def spread(x): return (max(x)-min(x))/med(x)*100 if len(x)>1 and med(x) else 0
def agg(prefix,phase,keys):
    res={}
    for v in ('old','new'):
        rs=[load(os.path.basename(t)) for t in sorted(glob.glob(f'{RUNS}/{prefix}-{v}-r*'))]
        rs=[r for r in rs if r and phase in r]
        res[v]=rs
    return res
if __name__=='__main__':
    prefix=sys.argv[1]; phases=sys.argv[2].split(',')
    for ph in phases:
        print('==',prefix,ph)
        for v in ('old','new'):
            tags=sorted(glob.glob(f'{RUNS}/{prefix}-{v}-r*'))
            for t in tags:
                r=load(os.path.basename(t))
                if not r or ph not in r: print(v,os.path.basename(t),'missing'); continue
                o=r[ph]
                print(v,os.path.basename(t),'load',r['_load'],' wf/commit %.1f flush %.1f'%(o['wf_commit'],o['wf_flush']),'cnt',o['wf_count'],'mean %.1f p0 %.1f p25 %.1f p50 %.1f p95 %.1f p99 %.1f tps %.0f'%(o['mean'],o['p0'],o['p25'],o['p50'],o['p95'],o['p99'],o['tps']),
                  'syncs',o.get('d_syncs'),'seg',o.get('d_seg'),'synced',o.get('d_synced'),'live',o.get('live'),'B/c %.0f'%o.get('bytes',0),'cpu',o['srvcpu'])
