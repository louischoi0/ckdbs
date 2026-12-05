import statistics as st
from ev1 import load
cells={}
tot=0
for rep in ['rep1','rep2','rep3']:
    d,w0,tps,rolls,cks,off,b=load(rep)
    n=len(tps)
    ck=[(kv['start_ns']/1e9+off-w0,kv['end_ns']/1e9+off-w0) for t,kv in cks]
    for t,kv in rolls:
        a=kv['start_ns']/1e9+off-w0
        if not 0<=a<n: continue
        g=kv['sync_gate_us']
        inrun=any(s<=a<=e for s,e in ck)
        near=any(e<a<=e+1.0 for s,e in ck)
        cls='0' if g==0 else '<1ms' if g<1000 else '1-8ms' if g<8000 else '8-16ms' if g<16000 else '>=16ms'
        where='in-run' if inrun else ('<=1s after' if near else 'elsewhere')
        c=cells.setdefault((where,cls),[0,0]); c[0]+=1; c[1]+=g; tot+=g
ws=['in-run','<=1s after','elsewhere']; cs=['0','<1ms','1-8ms','8-16ms','>=16ms']
print('rolls / share of gate-wait sum (pct), 3 kept reps; total gate ms %.0f'%(tot/1e3))
for w in ws:
    print('%-11s'%w,' | '.join('%s: %3d / %4.1f%%'%(c,cells.get((w,c),[0,0])[0],100*cells.get((w,c),[0,0])[1]/tot) for c in cs), '| rolls',sum(cells.get((w,c),[0,0])[0] for c in cs),'share %.1f%%'%(100*sum(cells.get((w,c),[0,0])[1] for c in cs)/tot))
for c in cs: print(c,'all: rolls',sum(cells.get((w,c),[0,0])[0] for w in ws),'share %.1f%%'%(100*sum(cells.get((w,c),[0,0])[1] for w in ws)/tot))
