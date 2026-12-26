import sys,re,glob,collections
def dev(k):
  L=[[int(v) for v in l.split()] for l in open(f'dev/{k}.txt').read().splitlines()[:-1]]
  return L
for k in sys.argv[1:]:
  rd=[l.split()[-1] for l in open('cells.txt') if l.startswith(k+' ')][0]
  p=[x for x in glob.glob(rd+'/DBC*/rep*') if 'discard' not in x][0]
  runs=[]
  for l in open(p+'/engine.log',errors='replace'):
    if '[checkpoint] run:' in l: runs.append({a:int(b) for a,b in re.findall(r'(\w+)=(-?\d+)',l)})
  L=dev(k); t0=L[0][0]; t1=L[-1][0]
  rs=[r for r in runs if r['start_ns']>t0+250e9 and r['end_ns']<t1]
  # 0.5 s bins
  bins={}
  for r in L: bins.setdefault((r[0]-t0)//500000000,r)
  ks=sorted(bins); st={}
  for a,b in zip(ks,ks[1:]):
    A,B=bins[a],bins[b]; n=B[8]-A[8]; st[a]=((B[9]-A[9])/max(n,1)>=4 or n==0, (B[6]-A[6])*512/5e5, n,(B[3]-A[3]))
  H=collections.defaultdict(lambda:[0,0,0,0,0])
  for r in rs:
    for b in range(int((r['start_ns']-t0)//5e8),int((r['start_ns']-t0)//5e8)+40):
      if b in st:
        h=H[(b-int((r['start_ns']-t0)//5e8))//2]; h[0]+=1; h[1]+=st[b][0]; h[2]+=st[b][1]; h[3]+=st[b][2]; h[4]+=st[b][3]
  print(k,len(rs),'runs; wall s mean %.1f'%(sum(r['end_ns']-r['start_ns'] for r in rs)/len(rs)/1e9)); print('  s from run start: stall%/MB/s/flushes/reads ',' '.join(f"{i}:{100*h[1]//h[0]}/{h[2]/h[0]:.0f}/{2*h[3]/h[0]:.0f}/{2*h[4]/h[0]:.0f}" for i,h in sorted(H.items())))
  if k==sys.argv[1]: print(rs[5])
