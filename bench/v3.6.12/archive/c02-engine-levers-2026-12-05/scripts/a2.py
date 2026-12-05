import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(B+rep+'/collect.json'))
d=json.load(open(B+rep+'/driver.json'))
for k in ['samples','waits','lock_episodes','statements']:
    v=c[k]
    print(k,type(v).__name__,len(v) if hasattr(v,"__len__") else v)
    if isinstance(v,list) and v:
        x=v[0]; print('  first:',str(x)[:600])
    elif isinstance(v,dict):
        for kk,vv in list(v.items())[:10]: print('  ',kk,str(vv)[:300])
print('sample_ms',c['sample_ms'],'window_ns',c['window_ns'])
es,ee=c['engine_start'],c['engine_end']
print('relation_stats')
rs={r[1]:r for r in es['relation_stats']}
for r in ee['relation_stats']:
    s=rs.get(r[1])
    if r[1].startswith('oc_'):
        print(r[1],'start',s[2:],'end',r[2:])
# statement stats
ss={r[0]:r for r in es['statement_stats']}
rows=[]
for r in ee['statement_stats']:
    s=ss.get(r[0],[r[0]]+[0]*8)
    f=lambda i:(r[i] or 0)-(s[i] or 0)
    rows.append((r[0],f(1),f(2),f(3),r[4],f(5),f(6),f(7),f(8)))
rows.sort(key=lambda x:-x[3])
print('shape | calls refused total_s mean_us max_us rows/call pages/call reads cpu_us/call')
for r in rows[:40]:
    if r[1]>0:
        print(r[0][:110],'|',r[1],r[2],round(r[3]/1e6,1),round(r[3]/r[1],1),r[4],round(r[5]/r[1],2),round(r[6]/r[1],2),r[7],round(r[8]/r[1],1))
