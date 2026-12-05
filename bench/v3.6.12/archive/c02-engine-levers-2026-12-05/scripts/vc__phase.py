import sys,re,json,statistics as st,math
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/'
def load(rep):
    d=json.load(open(B+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9
    tps=d['series']['tps_1s']
    rolls=[];cks=[]
    for line in open(S+rep+'.cklines'):
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        t=int(line.split()[0])
        if '[wal] roll' in line: rolls.append((t,kv))
        elif 'checkpoint] run:' in line: cks.append((t,kv))
    offs=[t - kv['end_ns']/1e9 for t,kv in rolls]
    off=st.median(offs)+0.5
    rt=[kv['start_ns']/1e9+off-w0 for t,kv in rolls]
    ck=[(kv['start_ns']/1e9+off-w0, kv['end_ns']/1e9+off-w0, kv) for t,kv in cks]
    return tps,rt,ck
def acf(x,l):
    m=st.mean(x); v=sum((a-m)**2 for a in x)
    return sum((x[i]-m)*(x[i+l]-m) for i in range(len(x)-l))/v
for rep in sys.argv[1:]:
    tps,rt,ck=load(rep); n=len(tps)
    print('==',rep,'n',n,'mean',round(st.mean(tps)))
    print(' acf', ' '.join('%d:%.2f'%(l,acf(tps,l)) for l in (1,2,3,5,8,9,10,15,16,17,18,19,20,25,30,34,35,36,40,50,52,53)))
    # state per second
    state=['F' if t>=4000 else ('S' if t<2500 else 'M') for t in tps]
    # checkpoints starting in a second whose previous 2 seconds are both F: tps during
    res={'F':[], 'S':[], 'M':[]}
    for a,b,kv in ck:
        s=int(a)
        if 2<=s<n-3:
            pre=tps[s-2:s]; 
            key='F' if min(pre)>=4000 else ('S' if max(pre)<2500 else 'M')
            res[key].append((st.mean(pre), tps[s], tps[s+1], tps[s+2], kv['wall_us']/1e3, kv['log_park_us']/1e3, kv['data_park_us']/1e3, kv['pages'], a-s))
    for k,v in res.items():
        if not v: continue
        print('  ck starting after 2 %s seconds: n=%d pre=%.0f s0=%.0f s+1=%.0f s+2=%.0f wall=%.0f ms log_park=%.0f data_park=%.0f pages=%.0f startfrac=%.2f'%(
            k,len(v),*[st.mean(x[i] for x in v) for i in range(9)]))
    # Fast-run starts: first second of an F run of >=3
    starts=[]
    i=0
    while i<n:
        if state[i]=='F':
            j=i
            while j<n and tps[j]>=3500: j+=1
            if j-i>=3: starts.append((i,j-i))
            i=j
        else: i+=1
    print('  fast runs',len(starts),'mean len',round(st.mean(l for s,l in starts),2),'start gaps',[starts[k+1][0]-starts[k][0] for k in range(len(starts)-1)][:40])
    # phase of fast-run starts against 5 s checkpoint clock
    ck0=ck[0][0]
    ph=[round((s-ck0)%5.0,1) for s,l in starts]
    print('  fast start phase mod 5s (vs ck starts):',ph[:40])
    # seconds fully without checkpoint overlap vs with, split by state of neighbours
    ckfrac=[0.0]*n
    for a,b,kv in ck:
        for s in range(max(0,int(a)),min(n,int(b)+1)):
            ckfrac[s]+=max(0,min(b,s+1)-max(a,s))
    for lab,cond in (('no ck',lambda f:f==0),('ck>0',lambda f:f>0)):
        for stt in 'FMS':
            xs=[tps[s] for s in range(n) if cond(ckfrac[s]) and state[s]==stt]
            print('   %s state %s: n=%d'%(lab,stt,len(xs)), end=';')
        print()
    # slow seconds without any checkpoint overlap in s-1..s+1
    slow_nock=[s for s in range(1,n-1) if state[s]=='S' and ckfrac[s-1]==0 and ckfrac[s]==0]
    print('  slow seconds with no checkpoint in s-1..s:',len(slow_nock),'of',state.count('S'))
