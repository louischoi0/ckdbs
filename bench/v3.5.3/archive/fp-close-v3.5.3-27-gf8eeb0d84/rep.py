import json,sys,statistics as st
recs=[]
for f in sys.argv[1:]: recs+=json.load(open(f))
cells=["sel","upd","updabs","ins","walk_date","walk_ext"]
by={}
for r in recs: by.setdefault(r['arm'],{})[r['round']]=r
rounds=sorted(by['A'])
print("rounds",len(rounds),"loads",min(float(r['load1']) for r in recs),max(float(r['load1']) for r in recs))
def ratio(x,y,c):
    v=[by[x][n]['cells'][c]['cpu_us_per_stmt']/by[y][n]['cells'][c]['cpu_us_per_stmt'] for n in rounds if c in by[x][n]['cells'] and c in by[y][n]['cells']]
    return v
print("cell | A cpu med | B/A med [min,max] #>1 | B+ext/A | B+ext/B | A2/A")
for c in cells:
    row=[c]
    a=[by['A'][n]['cells'][c]['cpu_us_per_stmt'] for n in rounds if c in by['A'][n]['cells']]
    row.append(f"{st.median(a):.2f}" if a else "-")
    for x,y in (("B","A"),("B+ext","A"),("B+ext","B"),("A2","A")):
        v=ratio(x,y,c)
        if v: row.append(f"{st.median(v):.3f} [{min(v):.3f},{max(v):.3f}] {sum(1 for t in v if t>1)}/{len(v)}")
        else: row.append("-")
    print(" | ".join(row))
print("\nlatency medians over rounds (us): arm cell n p0 p25 p50 p95 p99 | cpu us/stmt med | stmts/s med")
for c in cells:
  for arm in ("A","B","B+ext","A2"):
    L=[by[arm][n]['cells'][c] for n in rounds if arm in by and n in by[arm] and c in by[arm][n]['cells']]
    if not L: continue
    m=lambda k: st.median(x['lat'][k] for x in L)
    print(f"{c} | {arm} | {L[0]['lat']['n']} | "+" | ".join(f"{m(f'p{p}_us'):.1f}" for p in (0,25,50,95,99))+f" | {st.median(x['cpu_us_per_stmt'] for x in L):.2f} | {st.median(x['stmts_per_s'] for x in L):.0f}")
# walk_ext vs walk_date in B+ext
v=[by['B+ext'][n]['cells']['walk_ext']['cpu_us_per_stmt'] for n in rounds]
d=[by['B+ext'][n]['cells']['walk_date']['cpu_us_per_stmt'] for n in rounds]
print("walk_ext cpu med",st.median(v),"min",min(v),"max",max(v),"walk_date(B+ext) med",st.median(d), "ratio med",st.median([a/b for a,b in zip(v,d)]))
print("rows",by['B+ext'][rounds[0]]['cells']['walk_ext']['rows'],by['B+ext'][rounds[0]]['cells']['walk_date']['rows'])
print("loads per arm-round:",[ (r['round'],r['arm'],r['load1']) for r in recs][:0])
print("start",min(r['start_utc'] for r in recs), "wall total",sum(r['wall_s'] for r in recs))
