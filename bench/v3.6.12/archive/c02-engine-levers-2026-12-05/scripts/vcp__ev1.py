import json,re,sys,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/'
def load(rep):
    d=json.load(open(B+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']
    rolls=[];cks=[]
    for line in open(S+rep+'.cklines',errors='replace'):
        t=int(line.split()[0])
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        if '[wal] roll' in line: rolls.append((t,kv))
        elif 'checkpoint] run:' in line: cks.append((t,kv))
    us=[t-kv['end_ns']/1e9 for t,kv in rolls+cks]
    off_lo=max(us); off_hi=min(us)+1
    off=(off_lo+off_hi)/2
    return d,w0,tps,rolls,cks,off,(off_lo,off_hi)
def corr(x,y):
    mx=st.mean(x);my=st.mean(y)
    return sum((a-mx)*(b-my) for a,b in zip(x,y))/((sum((a-mx)**2 for a in x)*sum((b-my)**2 for b in y))**.5)
if __name__=='__main__':
  for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d,w0,tps,rolls,cks,off,b=load(rep)
    n=len(tps)
    print('==',rep,'offset bounds',b,'width',b[1]-b[0],'n tps',n,'window s',(d['window']['end_unix_ns']-d['window']['start_unix_ns'])/1e9)
    ck=[(kv['start_ns']/1e9+off-w0,kv['end_ns']/1e9+off-w0,kv) for t,kv in cks]
    ckf=[0.0]*n
    for a,e,kv in ck:
        for s in range(max(0,int(a)),min(n,int(e)+1)):
            ckf[s]+=max(0,min(e,s+1)-max(a,s))
    # lagged cross-correlation tps[t] vs ckf[t-lag]
    print('  xcorr(tps[t], ckf[t-lag]) lag -4..6:',' '.join('%d:%.2f'%(l,corr(tps[max(0,l):n+min(0,l)],ckf[max(0,-l):n-max(0,l)])) for l in range(-4,7)))
    # event study: tps in 1-s bins relative to checkpoint start (use sub-second: second index floor(a)+k)
    inw=[(a,e,kv) for a,e,kv in ck if 6<=a<n-8]
    def es(sel,label):
        rows=[c for c in inw if sel(c)]
        if not rows: return
        out=[]
        for k in range(-5,8):
            out.append(st.mean(tps[int(a)+k] for a,e,kv in rows))
        print('   %-26s n=%3d  tps at start-second offset -5..+7: %s'%(label,len(rows),' '.join('%4d'%x for x in out)))
    es(lambda c:True,'all runs')
    es(lambda c:c[2]['wall_us']<500000,'short (<0.5 s)')
    es(lambda c:c[2]['wall_us']>=500000,'long (>=0.5 s)')
    es(lambda c:c[2]['wall_us']>=1200000,'long (>=1.2 s)')
    # state before start: mean tps of seconds -2,-1
    pre=lambda c: (tps[int(c[0])-2]+tps[int(c[0])-1])/2
    es(lambda c:pre(c)>=4000,'pre-state fast (>=4000)')
    es(lambda c:2500<=pre(c)<4000,'pre-state mid')
    es(lambda c:pre(c)<2500,'pre-state slow (<2500)')
    # duration by pre-state
    for lab,sel in (('fast',lambda c:pre(c)>=4000),('mid',lambda c:2500<=pre(c)<4000),('slow',lambda c:pre(c)<2500)):
        r=[c for c in inw if sel(c)]
        if r: print('     pre-%s: n %d mean wall %.0f ms, pages %.0f, log_park %.0f ms, data_park %.0f ms, share long %.2f'%(lab,len(r),st.mean(c[2]['wall_us'] for c in r)/1e3,st.mean(c[2]['pages'] for c in r),st.mean(c[2]['log_park_us'] for c in r)/1e3,st.mean(c[2]['data_park_us'] for c in r)/1e3,sum(c[2]['wall_us']>=500000 for c in r)/len(r)))
    # by core
    bc={}
    for a,e,kv in inw: bc.setdefault(kv['core'],[]).append(kv)
    print('   by core: '+' | '.join('c%d n%d wall %.0f pg %.0f'%(c,len(v),st.mean(k['wall_us'] for k in v)/1e3,st.mean(k['pages'] for k in v)) for c,v in sorted(bc.items())))
    gaps=[b_[0]-a_[0] for a_,b_ in zip(ck,ck[1:]) if 0<=a_[0]<n]
    print('   start gaps: mean %.3f min %.3f max %.3f'%(st.mean(gaps),min(gaps),max(gaps)))
