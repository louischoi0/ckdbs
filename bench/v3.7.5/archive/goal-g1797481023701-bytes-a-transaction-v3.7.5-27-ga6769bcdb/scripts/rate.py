import sys
for f in sys.argv[1:]:
  L=[l.split() for l in open(f).read().splitlines()[:-1]]; b=int(L[0][0]); sec={}
  for r in L: sec.setdefault((int(r[0])-b)//10**9,[int(v) for v in r])
  ks=sorted(sec); o=[[q-p for p,q in zip(sec[a],sec[c])] for a,c in zip(ks,ks[1:])][50:-15]
  print(f.split('/')[-1],' '.join('%.0f/%.0f%%/%.0f/%dk'%(sum(x[6] for x in w)*512/1e6/len(w),100*sum(x[9]/max(x[8],1)>=4 for x in w)/len(w),sum(x[8] for x in w)/len(w),sum(x[6] for x in w)/2/max(1,sum(x[4] for x in w))) for w in (o[i:i+60] for i in range(0,len(o)-30,60))))
