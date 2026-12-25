# sum.py: every cell in cells.txt: NOPM, stalls, log files, CPU, commit wait, percentiles
import sys,json,glob,subprocess,re,os,numpy as np
rows=[]
for l in open('cells.txt'):
    c,case,b,d=l.split(); r=glob.glob(d+'/*/rep1')[0]
    j=json.load(open(r+'/driver.json')); k=json.load(open(r+'/collect.json')); w0,w1=[x/1e9 for x in k['window_ns']]
    n=sum(t['commits'] for t in j['tx'].values()); a,z=k['os_start'],k['os_end']
    cpu=(z['cpu']['usage_usec']-a['cpu']['usage_usec'])/n; wr=(z['disk']['write_sectors']-a['disk']['write_sectors'])*512/1e6/600
    s=subprocess.run([sys.executable,'attrib.py',c],capture_output=True,text=True).stdout; st=re.search(r'stalled (\d+)',s); ins=re.search(r'between runs (\S+)',s)
    cnt=[];t=None;m=0
    for x in open(f'watch/{c}.txt'):
        if x.startswith('T '):
            if t and w0<=t<=w1: cnt.append(m)
            t=float(x[2:]); m=0
        elif re.search(r' (wal|pool)-\S+$',x.strip()): m+=1
    cw='';
    if 'wait_stats' in k.get('engine_end',{}):
        f=lambda e:sum(q[4] for q in e['wait_stats'] if q[1]=='commit.wal_flush'); g=lambda e,nm:sum(q[4] for q in e['wait_stats'] if q[1]==nm)
        names={q[1] for q in k['engine_end']['wait_stats']}; o=sorted(((g(k['engine_end'],nm)-g(k['engine_start'],nm))/1e6,nm) for nm in names)[::-1][:4]; cw=' '.join(f'{nm}={v:.0f}s' for v,nm in o)
    ch=j['aborts']; probe=re.search(r'probe ([\d,]+)',open(c+'.log').read())
    print(f"{c} {case[6:9]} nopm {j['throughput']['nopm']:.0f} stalled {st and st[1]} betweenruns {ins and ins[1]} files {np.percentile(cnt,50) if cnt else None}/{np.percentile(cnt,90) if cnt else None} MB/s {wr:.0f} fl/s {(z['disk']['flushes']-a['disk']['flushes'])/600:.0f} cpu/tx {cpu:.0f} probe {probe and probe[1]} failed {j['failed']} aborts {ch}\n    waits {cw}")
    for tn in ('new_order','payment','delivery','order_status','stock_level'):
        q=j['tx'][tn]; print(f"    {tn:13s} p50 {q['p50_ms']:.2f} p90 {q['p90_ms']:.2f} p95 {q['p95_ms']:.2f} p99 {q['p99_ms']:.2f} p99.9 {q['p999_ms']:.2f} max {q['max_ms']:.0f}")
