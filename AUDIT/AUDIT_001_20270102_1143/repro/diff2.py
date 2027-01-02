import sys,random,sqlite3; from srv import *
seed=int(sys.argv[1]); OUT=len(sys.argv)>2; R=random.Random(seed); s=Srv(f'diff{seed}',port=26200+seed,cores=int(os.environ.get('CORES','1')))
T={'a':['id','x','y','z'],'b':['id','x','y','z'],'d':['id','x','y','z']}
L=sqlite3.connect(':memory:'); c=s.c(); 
def both(sql):
    L.execute(sql)
    rows,tag,err=c.fetch(sql)
    if err: raise SystemExit('setup '+sql[:200]+str(err))
for t in T:
    L.execute(f"CREATE TABLE {t} (id INTEGER PRIMARY KEY, x INTEGER, y INTEGER, z INTEGER)")
    _,_,e=c.fetch(f"CREATE TABLE {t} (id int64 PRIMARY KEY, x int64 NOT NULL, y int64 NULL, z int64 NULL)" + (" HEAP" if t=='b' else "")); assert not e,e
    v=",".join("(%d,%d,%s,%s)"%(i,R.randint(-3,8),R.choice(['NULL']+[str(R.randint(-3,8)) for _ in range(5)]),R.choice(['NULL']+[str(R.randint(-3,8)) for _ in range(5)])) for i in range(1,R.choice([1,12,40])+1)); both(f"INSERT INTO {t} VALUES {v}")
both("UPDATE a SET y = 3 WHERE x = 2"); both("DELETE FROM b WHERE x = 1")
for i,(t,k) in enumerate([('a','x'),('b','x'),('d','x')]):
    if R.random()<.7: _,_,e=c.fetch(f"CREATE INDEX i{i} ON {t} ({k})"); assert not e,e
def col(sc): t=R.choice(sc); return f"{t}.{R.choice(['id','x','y','z'])}"
def pred(sc,depth):
    k=R.random()
    if depth>0 and k<.35:
        al='s%d'%depth; t=R.choice(list(T)); inner=sc+[al]; p=pred_list(inner if R.random()<.6 else [al],depth-1); pj=col(inner if (R.random()<.35 and OUT) else [al])
        f=R.choice(['in','notin','ex','nex'])
        if f=='in': return f"{col(sc)} IN (SELECT {pj} FROM {t} AS {al} WHERE {p})"
        if f=='notin': return f"{col(sc)} NOT IN (SELECT {pj} FROM {t} AS {al} WHERE {p})"
        return ("NOT " if f=='nex' else "")+f"EXISTS (SELECT {al}.id FROM {t} AS {al} WHERE {p})"
    if k<.5: return f"{col(sc)} IN ({','.join(str(R.randint(-3,8)) for _ in range(3))})"
    if k<.58: return f"{col(sc)} IS {R.choice(['','NOT '])}NULL"
    if k<.66: return f"{col(sc)} BETWEEN {R.randint(-3,3)} AND {R.randint(2,8)}"
    if k<.8: return f"{col(sc)} {R.choice(['=','<','>','<=','>=','!='])} {col(sc)}"
    return f"{col(sc)} {R.choice(['=','<','>','<=','>=','!='])} {R.randint(-3,8)}"
def pred_list(sc,depth):
    p=pred(sc,depth)
    for _ in range(R.choice([0,1,1,2])):
        q2=pred(sc,depth); p=f"({p} OR {q2})" if R.random()<.35 else f"{p} AND {q2}"
    return p
n=bad=ref=0; kinds={}; t0=time.time()
while time.time()-t0<38:
    k=R.randint(1,3); al=['q%d'%i for i in range(k)]; ts=[R.choice(list(T)) for _ in al]
    frm=f"{ts[0]} AS q0"; sc=['q0']
    for i in range(1,k): sc2=sc+[al[i]]; frm+=f" {R.choice(['JOIN','JOIN','LEFT JOIN'])} {ts[i]} AS {al[i]} ON {al[i]}.{R.choice(['id','x','y'])} = {col(sc)}"; sc=sc2
    sel=", ".join(col(sc) for _ in range(2)); tail=''
    m=R.random()
    if m<.2: sel=f"COUNT(*), SUM({col(sc)}), MIN({col(sc)}), COUNT({col(sc)})"
    elif m<.35: g=col(sc); sel=f"{g}, COUNT(*), MAX({col(sc)})"; tail=f" GROUP BY {g}"
    elif m<.45: sel="DISTINCT "+sel
    sql=f"SELECT {sel} FROM {frm} WHERE {pred_list(sc,2)}{tail}"
    want=sorted([tuple(None if v is None else str(v) for v in r) for r in L.execute(sql).fetchall()],key=str)
    try: rows,tag,err=c.fetch(sql)
    except Exception as e: print('CONN',sql,e, s.p.poll()); break
    n+=1
    if err: ref+=1; kk=str(err)[:60]; kinds.setdefault(kk,[0,sql])[0]+=1; continue
    got=sorted([tuple(r) for r in rows],key=str)
    if got!=want:
        bad+=1
        if bad<=6: print('DIFF want',want[:4],len(want),'got',got[:4],len(got),'\n  ',sql)
print(f'seed={seed} n={n} refused={ref} diffs={bad}'); [print('  refused',v[0],k,'|',v[1][:260]) for k,v in sorted(kinds.items(),key=lambda x:-x[1][0])[:5]]
s.stop()
