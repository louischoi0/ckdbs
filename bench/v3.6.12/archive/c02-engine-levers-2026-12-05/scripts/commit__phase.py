import sys,re,json,statistics as st
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/commit')
import timeline, io, contextlib
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/'
agg={'fast':[], 'mid':[], 'slow':[]}
secs={'fast':0,'mid':0,'slow':0}; tx={'fast':0,'mid':0,'slow':0}
for rep in ['rep1','rep2','rep3']:
    with contextlib.redirect_stdout(io.StringIO()):
        tps,ckfrac,rt,ck,off,w0=timeline.run(rep)
    n=len(tps)
    # smooth phase: 3-second centered mean
    def cls(s):
        v=tps[s]
        return 'fast' if v>=4000 else ('slow' if v<2500 else 'mid')
    for s in range(n):
        secs[cls(s)]+=1; tx[cls(s)]+=tps[s]
    for line in open(S+rep+'.cklines'):
        if '[wal] roll' not in line: continue
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        a=kv['start_ns']/1e9+off-w0
        if 0<=a<n: agg[cls(int(a))].append(kv)
tot=sum(secs.values())
for k in ('fast','mid','slow'):
    r=agg[k]
    g=sorted(x['sync_gate_us'] for x in r); own=sorted(x['sync_us'] for x in r); hd=sorted(x['header_us'] for x in r); ds=sorted(x['dirsync_us'] for x in r)
    q=lambda a,p:a[min(len(a)-1,int(p*len(a)))]
    print(k,'seconds',secs[k],'(%.1f%%)'%(100*secs[k]/tot),'mean tps',round(tx[k]/secs[k]),'tx share %.1f%%'%(100*tx[k]/sum(tx.values())),'rolls',len(r))
    print('   gate wait us: mean %.0f p50 %d p75 %d p90 %d max %d ; P(>4ms) %.2f P(>8ms) %.2f'%(st.mean(g),q(g,.5),q(g,.75),q(g,.9),g[-1],sum(1 for v in g if v>4000)/len(g),sum(1 for v in g if v>8000)/len(g)))
    print('   roll own (seal) sync us: mean %.0f p50 %d p90 %d max %d ; header fdatasync us p50 %d p90 %d ; dirsync p50 %d p90 %d'%(st.mean(own),q(own,.5),q(own,.9),own[-1],q(hd,.5),q(hd,.9),q(ds,.5),q(ds,.9)))
print('if all seconds ran at the fast class mean: x%.2f'%( (tx['fast']/secs['fast'])/(sum(tx.values())/tot)))
