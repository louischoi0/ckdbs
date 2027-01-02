import sys,random,sqlite3; from srv import *
seed=int(sys.argv[1]); OUT=len(sys.argv)>2; R=random.Random(seed); s=Srv(f'diffw{seed}',port=26300+seed,cores=int(os.environ.get('CORES','1')))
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
n=bad=ref=hit=0; kinds={}; t0=time.time(); L.isolation_level=None
ALL=lambda t: f"SELECT id, x, y, z FROM {t}"
norm=lambda rs: sorted([tuple(None if v is None else str(v) for v in r) for r in rs],key=str)
while time.time()-t0<38:
    t=R.choice(list(T)); p=pred_list([t],2)
    if 'SELECT' not in p: continue
    sql=f"DELETE FROM {t} WHERE {p}" if R.random()<.5 else f"UPDATE {t} SET z = 77 WHERE {p}"
    L.execute('BEGIN'); L.execute(sql); want=norm(L.execute(ALL(t)).fetchall()); ch=L.execute('SELECT changes()').fetchone()[0]; L.execute('ROLLBACK')
    _,_,e=c.fetch('BEGIN'); assert not e,e
    _,tag,err=c.fetch(sql)
    got=None if err else norm(c.fetch(ALL(t))[0])
    _,_,e=c.fetch('ROLLBACK'); assert not e,(e,sql)
    n+=1
    if err: ref+=1; kk=str(err)[:60]; kinds.setdefault(kk,[0,sql])[0]+=1; continue
    hit+=ch>0
    if got!=want:
        bad+=1
        if bad<=6: print('DIFF want',len(want),'got',len(got),[x for x in want if x not in got][:3],[x for x in got if x not in want][:3],'\n  ',sql)
print(f'write seed={seed} n={n} matched_some={hit} refused={ref} diffs={bad}'); [print('  refused',v[0],k,'|',v[1][:260]) for k,v in sorted(kinds.items(),key=lambda x:-x[1][0])[:5]]
s.stop()
