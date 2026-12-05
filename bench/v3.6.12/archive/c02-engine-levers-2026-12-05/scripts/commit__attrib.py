import sys,re,json,statistics as st,io,contextlib
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/commit')
import timeline
S='/tmp/claude-1000/s/400469866438/scratchpad/'
tot={'in_ck':[0,0.0],'after_ck_1s':[0,0.0],'else':[0,0.0]}
ph={}
for rep in ['rep1','rep2','rep3']:
    with contextlib.redirect_stdout(io.StringIO()):
        tps,ckfrac,rt,ck,off,w0=timeline.run(rep)
    cks=[(a,b) for a,b,p,c in ck]
    for line in open(S+rep+'.cklines'):
        if '[wal] roll' not in line: continue
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        a=kv['start_ns']/1e9+off-w0
        if not 0<=a<600: continue
        k='else'
        for s,e in cks:
            if s<=a<=e: k='in_ck'; break
            if e<a<=e+1.0: k='after_ck_1s'
        tot[k][0]+=1; tot[k][1]+=kv['sync_gate_us']
        # phase within the 5 s checkpoint period: time since last checkpoint start
        last=max([s for s,e in cks if s<=a],default=None)
        if last is not None:
            b=int((a-last)*2)/2
            ph.setdefault(b,[0,0.0]); ph[b][0]+=1; ph[b][1]+=kv['sync_gate_us']
N=sum(v[0] for v in tot.values()); T=sum(v[1] for v in tot.values())
for k,v in tot.items():
    print('%-12s rolls %4d (%.1f%%)  gate wait sum %.0f ms (%.1f%%)  mean %.0f us'%(k,v[0],100*v[0]/N,v[1]/1e3,100*v[1]/T,v[1]/max(1,v[0])))
print('by time since checkpoint start (0.5 s bins): bin rolls mean_gate_us share_of_sum')
for b in sorted(ph):
    if b<=5: print('  %.1f %4d %7.0f %.3f'%(b,ph[b][0],ph[b][1]/ph[b][0],ph[b][1]/T))
