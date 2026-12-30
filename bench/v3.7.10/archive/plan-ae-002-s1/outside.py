import json,os
D=os.path.expanduser("~/bench-runs/plan-ae-002-s1/")
r1=[r for r in json.load(open(D+"run1.json")) if "lat" in r]
cells=list(dict.fromkeys((r["config"],r["kind"],w) for r in r1 for w in r["lat"]))
tot={}
for a,b in (("auto","manual"),("endless","manual"),("manual","base")):
  W=B=n=0
  for c,k,w in cells:
    g=lambda arm:[r for r in r1 if (r["config"],r["kind"],r["arm"])==(c,k,arm)]
    for m,f,s in (("tps",lambda r:r["tps"],-1),("p50",lambda r:r["lat"][w]["p50"],1),("p99",lambda r:r["lat"][w]["p99"],1)):
      if m=="tps" and w!=list(g(a)[0]["lat"])[0]: continue
      x=[f(r) for r in g(a)];y=[f(r) for r in g(b)];mean=sum(x)/len(x);n+=1
      hi,lo=mean>max(y),mean<min(y)
      worse=(hi if s>0 else lo);better=(lo if s>0 else hi)
      W+=worse;B+=better
      if worse: print("WORSE",a,b,c,k,w,m,round(mean,1),"vs",round(min(y),1),round(max(y),1),"steps",sum(r["gather"]["gather_steps"] for r in g(a)))
  print(a,"vs",b,"comparisons",n,"worse outside",W,"better outside",B)
