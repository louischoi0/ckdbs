import sys
for f in sys.argv[1:]:
  L=[l.split() for l in open(f).read().splitlines()[:-1]]; b=int(L[0][0]); sec={}
  for r in L:
    s=(int(r[0])-b)//10**9
    sec.setdefault(s,[int(v) for v in r])
  ks=sorted(sec); o=[]
  for a,c in zip(ks,ks[1:]):
    x=[q-p for p,q in zip(sec[a],sec[c])]
    o.append(x)
  o=o[170:-15]
  TH=sorted(x[3] for x in o)[int(len(o)*.75)]
  def m(v,fn): return sum(map(fn,v))/max(len(v),1)
  fl=lambda x:x[9]/max(x[8],1)
  bad=[x for x in o if fl(x)>=4]; good=[x for x in o if fl(x)<4]
  hr=[x for x in o if x[3]>TH]; lr=[x for x in o if x[3]<=TH]
  print(f.split('/')[-1],len(o),'s; read IO/s bad %.0f good %.0f'%(m(bad,lambda x:x[3]),m(good,lambda x:x[3])),'| seconds of the top quarter of read IO: %d, stall share %.0f%%; other: %d, stall share %.0f%%'%(len(hr),100*m(hr,lambda x:fl(x)>=4),len(lr),100*m(lr,lambda x:fl(x)>=4)))
  if '-v' in sys.argv: pass
