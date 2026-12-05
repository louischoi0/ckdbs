import re,sys,json,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/commit/'
def pct(a,p):
    a=sorted(a); 
    if not a: return 0
    return a[min(len(a)-1,int(p*len(a)))]
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/collect.json'))
    w0,w1=d['window_ns']
    # window_ns is wall-clock ns; roll lines have steady ns + wall seconds prefix
    rows=[]
    for line in open(S+'rolls_'+rep+'.txt'):
        t=int(line.split()[0])
        kv=dict(re.findall(r'(\w+)=(\w+)',line))
        kv['t']=t
        rows.append(kv)
    win=[r for r in rows if w0/1e9<=r['t']<=w1/1e9]
    print('==',rep,'rolls total',len(rows),'in window',len(win))
    g=lambda k:[int(r[k]) for r in win]
    for k in ['hold_us','seal_us','flush_us','sync_gate_us','sync_us','waited_sync_tail_us','create_us','header_us','dirsync_us','rename_us','body_wait_us']:
        a=g(k)
        print(f'  {k:22s} mean={st.mean(a):9.0f} p50={pct(a,.5):7d} p90={pct(a,.9):7d} p99={pct(a,.99):7d} max={max(a):8d} sum_ms={sum(a)/1000:.0f}')
    waited=[r for r in win if int(r['sync_gate_us'])>0]
    print('  rolls that waited at gate',len(waited),'of',len(win), 'waited_syncs dist',sorted(set((int(r['waited_syncs']),sum(1 for x in win if x['waited_syncs']==r['waited_syncs'])) for r in win)))
    import collections
    print('  body',collections.Counter(r['body'] for r in win))
    # length-biased sample of sync in flight lengths
    a=sorted(int(r['waited_sync_tail_us'])+int(r['waited_sync_rest_us']) for r in waited if int(r['waited_syncs'])==1)
    b=[0,128,256,512,1024,2048,4096,8192,16384,32768,65536,262144,10**9]
    hist=[sum(1 for x in a if b[i]<=x<b[i+1]) for i in range(len(b)-1)]
    print('  in-flight sync length (length-biased, waited_syncs==1) n=',len(a),'hist by',b[1:],hist)
    print('     time share by bucket',[round(sum(x for x in a if b[i]<=x<b[i+1])/max(1,sum(a)),3) for i in range(len(b)-1)], 'mean',st.mean(a) if a else 0)
    a2=sorted(int(r['sync_us']) for r in win)
    hist=[sum(1 for x in a2 if b[i]<=x<b[i+1]) for i in range(len(b)-1)]
    print('  roll own sync_us hist',hist)
    print('  sync_segs',collections.Counter(r['sync_segs'] for r in win),'synced',collections.Counter(r['sync_synced'] for r in win))
