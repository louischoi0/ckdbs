import json,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line): return dict(m.split('=',1) for m in line.split() if '=' in m)
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9; w1=d['window']['end_unix_ns']/1e9
    g=[];tail=[]
    for line in open(sp+rep+'.cklines',errors='replace'):
        u=int(line.split()[0])
        if 'wal] roll' in line and w0<=u<=w1:
            k=kv(line); g.append(int(k['sync_gate_us'])); 
            if int(k['waited_syncs'])>0: tail.append(int(k['waited_sync_tail_us'])/int(k['waited_syncs']))
    g.sort(); n=len(g); tot=sum(g)
    print(rep,'rolls',n,'sync_gate_us mean %.0f median %d p75 %d p90 %d p95 %d p99 %d max %d'%(st.mean(g),g[n//2],g[3*n//4],g[9*n//10],g[95*n//100],g[99*n//100],g[-1]))
    for th in (1000,5000,10000,20000,50000):
        print('   gate>%5d us: %3d rolls (%.1f%%), share of gate time %.1f%%'%(th,sum(x>th for x in g),100*sum(x>th for x in g)/n,100*sum(x for x in g if x>th)/tot))
