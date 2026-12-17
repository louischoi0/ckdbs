# device phases from a devsamp file: per second flush latency; stall = mean flush >= 4 ms or no flush
import sys
for f in sys.argv[1:]:
  L=[l.split() for l in open(f).read().splitlines()[:-1]]; b=int(L[0][0]); sec={}
  for r in L:
    s=(int(r[0])-b)//10**9
    if s not in sec: sec[s]=r
  ks=sorted(sec); out=[];
  for a,c in zip(ks,ks[1:]):
    x=[int(q)-int(p) for p,q in zip(sec[a],sec[c])]; out.append((a,x[6]*512/1e6,x[4],x[8],x[9]/max(x[8],1)))
  # the run: from the first second with >100 flushes lasting
  st=next(i for i,o in enumerate(out) if all(y[3]>5 for y in out[i:i+20])); out=out[st+10:]
  while out and out[-1][3]<5: out.pop()
  n=len(out); bad=[o for o in out if o[4]>=4]; good=[o for o in out if o[4]<4]
  m=lambda v,i: sum(o[i] for o in v)/max(len(v),1)
  print(f"{f.split('/')[-1]:22} {n}s stall {len(bad)/n*100:.0f}% | MB/s all {m(out,1):.0f} good {m(good,1):.0f} bad {m(bad,1):.0f} | flush/s good {m(good,3):.0f} bad {m(bad,3):.0f} | ms/fl good {m(good,4):.2f} bad {m(bad,4):.1f} | GB {sum(o[1] for o in out)/1e3:.1f}")
  print('   ',''.join('#' if o[4]>=15 else '+' if o[4]>=4 else '-' if o[4]>=1 else '.' for o in out))
