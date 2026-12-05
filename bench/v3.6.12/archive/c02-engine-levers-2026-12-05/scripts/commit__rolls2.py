import re,sys,json,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/commit/'
b=[0,1,64,128,256,512,1024,2048,4096,8192,16384,32768,65536,262144,10**9]
allw=[]
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/collect.json'))
    w0,w1=d['window_ns']
    win=[]
    for line in open(S+'rolls_'+rep+'.txt'):
        t=int(line.split()[0])
        if not (w0/1e9<=t<=w1/1e9): continue
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        win.append(kv)
    g=[r['sync_gate_us'] for r in win]
    h=[sum(1 for x in g if b[i]<=x<b[i+1]) for i in range(len(b)-1)]
    print('==',rep,'n',len(win))
    print('  gate wait hist edges',b[1:]); print('                 ',h)
    print('  gate wait sum share by bucket',[round(sum(x for x in g if b[i]<=x<b[i+1])/sum(g),3) for i in range(len(b)-1)])
    for k in (1,2):
        a=[r['waited_sync_tail_us']+r['waited_sync_rest_us'] for r in win if r['waited_syncs']==k]
        gg=[r['sync_gate_us'] for r in win if r['waited_syncs']==k]
        h=[sum(1 for x in a if b[i]<=x<b[i+1]) for i in range(len(b)-1)]
        print(f'  waited_syncs=={k}: n={len(a)} sum-of-waited-sync-lengths hist',h,'mean len',round(st.mean(a)),'mean gate',round(st.mean(gg)))
    if 'set-aside' not in rep: allw+=win
g=[r['sync_gate_us'] for r in allw]
n=len(g)
print('ALL kept reps n',n,'mean gate',st.mean(g))
for x in (0,100,250,500,1000,2000,4000,8000,16000,32000):
    print('  P(gate wait >',x,'us)=',round(sum(1 for v in g if v>x)/n,3))
