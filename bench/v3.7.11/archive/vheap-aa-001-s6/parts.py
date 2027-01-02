import sys,os,multiprocessing,argparse
W='/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-vheap-aa-001/tools'; sys.path.insert(0,W)
import vheap_aa_001_close as v, key_ab_001_close as ka
S=os.path.expanduser('~/bench-runs/vheap-aa-001/s6'); secs=6
for binary in sys.argv[1:]:
    a=argparse.Namespace(a=binary,b=binary,workdir=S+'/work'); ctx=multiprocessing.get_context('fork')
    with ka.server(a,'B',v.tables(a),1,262144,ka.NO_CHECKPOINT) as s:
        gate,kids=ctx.Barrier(17),[]
        for k in range(16):
            h,t=ctx.Pipe(False); p=ctx.Process(target=v.updater,args=('spill 200 B',k,secs,gate,t),daemon=True); p.start(); kids.append((p,h))
        gate.wait(); got=[h.recv()[1] for _,h in kids]
        for i in range(secs):
            part=sorted(x for l in got for x in l[len(l)*i//secs:len(l)*(i+1)//secs]); n=len(part)
            print(os.path.basename(binary),'s',i,n,*(f'{q} {part[int(n*q/100)]*1e6:.0f}' for q in (50,95,98,99,99.5)))
