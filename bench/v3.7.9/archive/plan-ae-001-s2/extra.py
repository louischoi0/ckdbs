"""PLAN-AE-001-S2: figures the results file quotes that report.out does not print. extra.py S2.json"""
import json, statistics as st, sys
d=json.load(open(sys.argv[1]))
for n,ks in {'single-100k':['j2 st=1','j2 st=3','j2 zp=1','j2 zp=1000','j1 st=3 L10'],'pair-100k':['j2 zp=1','j2 zp=1000','j1 st=1','j1 zp=1']}.items():
  for k in ks:
    c=d['relations'][n]['cells'][k]; print(n,k,{a:p['p50'] for a,p in c['pooled'].items()},'cut',c['cut'])
tot=0; bad=[]
for n,r in d['relations'].items():
  for k,c in r['cells'].items():
    p=c['pooled']; q=lambda a:st.median(b['qps'] for b in c['blocks'] if b['arm']==a)
    by=lambda a:[b['p50'] for b in sorted(c['blocks'],key=lambda b:b['round']) if b['arm']==a]
    for a in p:
      if a!='none' and min(x/y for x,y in zip(by('none'),by(a)))>=1.15:
        tot+=1
        if not(p['none']['p99']>p[a]['p99'] and q('none')<q(a)): bad.append((n,k,a,p['none']['p99'],p[a]['p99']))
print('arms that beat the captured one by the bar at p50:',tot,'; p99 or throughput disagreeing:',bad)
for n,r in d['relations'].items():
  w={}
  def add(k,v): w[k]=w.get(k,0)+v
  for c in r['cells'].values():
    for b in c['blocks']:
      if 'waits' in b:
        for k,v in b['waits'].items(): add(k,v[1]/1e6)
        add('timed',b['wall_s']); add('client',b['client_us']*b['calls']/1e6)
        for k,v in b['ash'].items():
          add('samples',v); add('late',v*k.endswith('/ 1')); add('not session',v*('/ session /' not in k)); add('not on_cpu',v*('on_cpu' not in k))
  print(n,{k:round(v,2) for k,v in w.items() if v>=0.01})
# Did every `+cu` arm enter `t` by the join key's index: ten entries an outer row, in every check.
import re
seen=wrong=0
for n,r in d['relations'].items():
  for k,c in r['cells'].items():
    for x in c['checks']:
      for a,v in x.items():
        if a.endswith('+cu'):
          line=next(s for s in v['steps'] if ' t opens=' in s)
          o,e=(int(re.search(w+r'=(\d+)',line)[1]) for w in ('opens','examined'))
          seen+=1; wrong+= e>10*o or 'IndexProbe' not in line
print('+cu arms checked:',seen,'; not by t_cu:',wrong)
print('device bytes in saturated blocks:',sum(b['read_bytes'] for r in d['relations'].values() for c in r['sat'].values() for b in c['blocks']))
print('highest load before a round:',max(h['loadavg'] for r in d['relations'].values() for h in r['host']))
