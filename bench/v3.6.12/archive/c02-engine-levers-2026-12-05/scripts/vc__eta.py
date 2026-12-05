import sys,statistics as st
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/vc')
from phase import load
alltp=[];
for rep in ['rep1','rep2','rep3']:
    tps,rt,ck=load(rep); n=len(tps)
    # checkpoint cadence: start times a (frac ~.9). second index of start s=int(a). 
    lag={l:[] for l in range(-2,5)}
    for a,b,kv in ck:
        s=int(a)
        for l in lag:
            if 0<=s+l<n: lag[l].append(tps[s+l])
    print(rep,'event-avg tps by lag from ck-start second:',{l:round(st.mean(v)) for l,v in lag.items()},'startfrac',round(st.mean(a-int(a) for a,b,kv in ck),2))
    # exact phase: per-second mean by phase of 5-s clock
    a0=ck[5][0]
    ph={k:[] for k in range(5)}
    for s in range(n):
        ph[int((s-a0)%5)].append(tps[s])
    print('   mean tps by 5 s phase (0 = second starting at a ck start):',{k:round(st.mean(v)) for k,v in ph.items()})
    # by fast/slow context: seconds whose s-1 was F
    ckstart=set(int(a)+1 for a,b,kv in ck)  # the second that holds most of the ck (start at .9)
    for lab,lo,hi in (('prev>=4000',4000,1e9),('prev 2500-4000',2500,4000),('prev<2500',0,2500)):
        w=[tps[s] for s in range(1,n) if lo<=tps[s-1]<hi and s in ckstart]
        wo=[tps[s] for s in range(1,n) if lo<=tps[s-1]<hi and s not in ckstart]
        print('   %s: with ck in this second n=%d mean=%.0f ; without n=%d mean=%.0f'%(lab,len(w),st.mean(w),len(wo),st.mean(wo)))
    # mean ck wall per rep, share by state
    # total: remove dip estimate
    base=st.mean([tps[s] for s in range(n) if s not in ckstart]); dip=st.mean([tps[s] for s in range(n) if s in ckstart])
    print('   non-ck-second mean %.0f, ck-second mean %.0f, overall %.0f -> if ck seconds matched others: +%.1f %%'%(base,dip,st.mean(tps),100*(base/st.mean(tps)-1)))
