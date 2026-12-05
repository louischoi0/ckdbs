import sys,statistics as st
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/vc')
from phase import load
for rep in ['rep1','rep2','rep3']:
    tps,rt,ck=load(rep); n=len(tps)
    rolls=[t for t in rt if 2<=t<n-2]
    with_roll=set(); 
    for t in rolls:
        s=int(t)
        with_roll.add(s)
    # residual vs neighbours
    def res(s): return tps[s]-(tps[s-1]+tps[s+1])/2
    a=[res(s) for s in range(1,n-1) if s in with_roll]
    b=[res(s) for s in range(1,n-1) if s not in with_roll]
    # seconds whose roll starts in first 0.6
    early=set(int(t) for t in rolls if t-int(t)<0.6)
    late=set(int(t) for t in rolls if t-int(t)>=0.6)
    e=[res(s) for s in range(1,n-1) if s in early and s not in late]
    # second after a late roll
    l=[res(s+1) for s in late if s+1<n-1 and (s+1) not in with_roll]
    print(rep,'rolls',len(rolls),'seconds with roll',len(a),'residual mean %.0f (se %.0f) ; without %d: %.0f (se %.0f)'%(st.mean(a),st.pstdev(a)/len(a)**.5,len(b),st.mean(b),st.pstdev(b)/len(b)**.5))
    print('   early-roll seconds n=%d residual %.0f (se %.0f); second after a late roll n=%d residual %.0f (se %.0f)'%(len(e),st.mean(e),st.pstdev(e)/len(e)**.5,len(l),st.mean(l),st.pstdev(l)/len(l)**.5))
    # roll interval vs tps: bytes per tx check and time between rolls distribution
    iv=[rt[i+1]-rt[i] for i in range(len(rt)-1) if 0<=rt[i]<n]
    iv.sort(); print('   roll interval s: p10 %.2f p50 %.2f p90 %.2f max %.2f'%(iv[len(iv)//10],iv[len(iv)//2],iv[9*len(iv)//10],iv[-1]))
