"""Narrow tables of tens of thousands of rows: index unions past their cap, long IN lists, ordered index walks over
many duplicates and delete marks, skip scans, Halloween updates, plans, statistics. usage: h41_big.py SEED SECONDS ROWS"""
import sys,random,sqlite3,time
from h41_srv import *
seed=int(sys.argv[1]); SECS=int(sys.argv[2]); N=int(sys.argv[3]); R=random.Random(seed)
conf=R.choice(['','buffer_pool_frames = 2048','index_purge_driver = on','join_order = planned'])
s=Srv(f'big{seed}',port=27130+seed%40,extra=conf,cores=R.choice([1,2])); c=s.c(); c2=s.c(); L=sqlite3.connect(':memory:',isolation_level=None)
def k(q,cc=None):
    r,t,e=(cc or c).fetch(q); return r,t,(str(e) if e else None)
def ok(q):
    r=k(q)
    if r[2]: raise SystemExit('SETUP '+q[:200]+r[2])
V=['a','b','h','e']
D='g int16 NOT NULL, x int32 NOT NULL, y int32 NOT NULL, z int64 NOT NULL, w int32 NULL, t varchar(16) NOT NULL'
ok(f'CREATE TABLE a (id int64 PRIMARY KEY, {D})'); ok(f'CREATE TABLE b (id int64 PRIMARY KEY, {D})'); ok(f'CREATE TABLE h (id int64 PRIMARY KEY, {D}) HEAP')
ok('CREATE TABLE e (g int16 NOT NULL, id int64 NOT NULL, x int32 NOT NULL, y int32 NOT NULL, z int64 NOT NULL, w int32 NULL, t varchar(16) NOT NULL, PRIMARY KEY (g BITS 5, id BITS 24))')
L.execute('CREATE TABLE a (id INTEGER PRIMARY KEY, g INT, x INT, y INT, z INT, w INT, t TEXT)'); C='id, g, x, y, z, w, t'
XD,YD,ZD=R.choice([5,40,400]),R.choice([3,30,3000]),R.choice([10**5,10**12,50])
def row(i): return (i,R.randint(0,20),int(R.random()**2*XD),R.randrange(YD),R.randint(-ZD,ZD),R.choice([None,R.randrange(10)]),'k%03d'%R.randrange(200)+R.choice(['','z'*20]))
def lit(r): return '('+', '.join('NULL' if v is None else repr(v) for v in r)+')'
def insert(rows):
    for j in range(0,len(rows),1000):
        t=', '.join(map(lit,rows[j:j+1000]))
        for v in V: ok(f'INSERT INTO {v} ({C}) VALUES {t}')
    L.executemany('INSERT INTO a VALUES (?,?,?,?,?,?,?)',rows)
ids=list(range(1,N+1)); 
if R.random()<.5: R.shuffle(ids)
insert([row(i) for i in ids]); nid=N+1
L.execute('CREATE INDEX lx ON a (x)'); L.execute('CREATE INDEX ly ON a (y)')
IX=[('x',),('y',),('x','y'),('y','x','z'),('z',),('g','x'),('x','id'),('t','x'),('x','z','y'),('g','y','id')]; mine={v:[] for v in V}
for v in 'bhe':
    for ix in R.sample(IX,4):
        cov=R.choice(['',' COVERING (t)']) if 't' not in ix else ''; n=f'i{v}_'+'_'.join(ix); 
        if not k(f"CREATE INDEX {n} ON {v} ({', '.join(ix)}){cov}")[2]: mine[v].append((n,ix))
if R.random()<.5:
    for v in V: k(f'GATHER STATISTICS ON {v} (x)'); k(f'GATHER STATISTICS ON {v}')
def anc():
    r=L.execute('SELECT * FROM a WHERE id>=? LIMIT 1',(R.randint(1,nid),)).fetchone(); return dict(zip(C.split(', '),r)) if r else dict(zip(C.split(', '),row(1)))
def val(col,a): 
    if R.random()<.75 and a[col] is not None: return a[col]
    return row(R.randint(1,nid))[C.split(', ').index(col)] or 0
def q1(col,a,wide=False):
    m=R.random(); f=lambda v:repr(v)
    if m<.45: return f'{col} = {f(val(col,a))}'
    if m<.6: return f"{col} IN ({', '.join(f(val(col,a)) if R.random()<.3 else f(row(R.randint(1,nid))[C.split(', ').index(col)] or 0) for _ in range(R.choice([2,5,300 if wide else 9])))})"
    l,h=sorted([val(col,a),val(col,a)]); 
    if m<.8: return f'{col} BETWEEN {f(l)} AND {f(h)}'
    return f"{col} {R.choice(['<','>','<=','>='])} {f(l)}"+(f" AND {col} {R.choice(['<','<='])} {f(h)}" if R.random()<.4 else '')
def where():
    a=anc(); m=R.random(); cs=['x','y','z','g','t','id','w']
    if m<.3: return '('+') OR ('.join(' AND '.join(q1(z,a) for z in R.choice(IX+[('id',)])[:R.choice([1,1,2])]) for _ in range(R.randint(2,5)))+')'
    if m<.75: ix=R.choice(IX); return ' AND '.join(q1(z,a,True) if j==0 and R.random()<.2 else (f'{z} = {val(z,a)!r}' if R.random()<.6 else q1(z,a)) for j,z in enumerate(ix[:R.randint(1,3)]))+(' AND '+q1(R.choice(cs),a) if R.random()<.3 else '')
    return ' AND '.join(q1(z,a) for z in R.sample(cs,R.randint(1,2)))
cnt=[0,0,0]; ref={}
def diff(q,v,want,got,ex=''):
    cnt[1]+=1
    if cnt[1]<8: print('DIFF',v,q[:700],'\n   want',len(want),str(want[:4])[:200],'\n   got ',len(got),str(got[:4])[:200],ex)
    sys.stdout.flush()
def query(l=None,cc=None,w=None):
    l=l or L; w=w or where(); m=R.random(); tail=''; exact=False
    if m<.25: sel='COUNT(*), SUM(x), MIN(z), MAX(t), COUNT(w)'
    elif m<.35: sel='x, COUNT(*), MAX(z)'; tail=' GROUP BY x'
    elif m<.45: sel='id, y'
    else:
        ix=R.choice(IX); d=R.choice(['',' DESC']); ob=[z for z in ix[R.randint(0,len(ix)-1):] if z!='id']+['id']
        if R.random()<.15: ob=['id']
        sel='id, x, z'; exact=True; tail=' ORDER BY '+', '.join(z+d for z in ob)+f' LIMIT {R.choice([1,10,100,3000])}'+R.choice(['','',' OFFSET 7',' OFFSET 500'])
    if R.random()<.1: w='id > 0'
    want=l.execute(f'SELECT {sel} FROM a WHERE {w}{tail}').fetchall(); want=[tuple(None if z is None else str(z) for z in r) for r in want]
    if len(want)>20000: return
    if not exact: want.sort(key=repr)
    for v in (V if R.random()<.3 else R.sample(V[1:],2)):
        al=f' AS {v}'; q=f'SELECT {sel} FROM {v} WHERE {w}{tail}'; qs=[q]
        if mine[v] and R.random()<.35:
            n=R.choice(mine[v])[0]; qs.append(q+f" PLAN (ACCESS {v} {R.choice(['SCAN','TUPLE_KEY',f'INDEX {n}',f'INDEX {n} (SKIP)',f'INDEX {n} (SKIP) CAP {R.choice([2,50,5000])}',f'INDEX {n} CAP {R.choice([3,100])}',f'INDEX {n} (ORDERED)',f'INDEX {n} (RANGE)'])})")
        for q in qs:
            r,_,e=k(q,cc); cnt[0]+=1
            if e: ref[e[:70]]=ref.get(e[:70],0)+1; continue
            g=[tuple(z) for z in r]
            if not exact: g.sort(key=repr)
            if g!=want: diff(q,v,want,g,'SNAP' if cc else '')
def join():
    a=anc(); w=f"m.id BETWEEN {a['id']} AND {a['id']+R.choice([5,60])}"; col=R.choice(['x','y','id','z','t']); w2=q1('n.'+R.choice(['y','g','w']),{f'n.{z}':v for z,v in a.items()}) if False else f"n.g < {R.randint(1,20)}"
    tail=R.choice(['',' ORDER BY n.id DESC, m.id LIMIT 9',' ORDER BY m.id, n.id LIMIT 30']); sel='m.id, n.id' if tail else 'COUNT(*), SUM(n.y), MIN(m.z)'
    sub=f"SELECT COUNT(*) FROM {{0}} AS m WHERE {w} AND {R.choice(['','NOT '])}EXISTS (SELECT n.id FROM {{1}} AS n WHERE n.{col} = m.{col} AND n.g = {R.randint(0,20)} AND n.id != m.id)"
    q=f'SELECT {sel} FROM {{0}} AS m JOIN {{1}} AS n ON n.{col} = m.{col} WHERE {w} AND {w2}{tail}' if R.random()<.6 else sub
    want=[tuple(None if z is None else str(z) for z in r) for r in L.execute(q.format('a','a')).fetchall()]
    for _ in range(2):
        u,v=R.choice(V),R.choice(V); r,_,e=k(q.format(u,v)); cnt[0]+=1
        if e: ref[e[:70]]=ref.get(e[:70],0)+1; continue
        if [tuple(z) for z in r]!=want: diff(q.format(u,v),u+v,want,r)
def dml():
    global nid
    m=R.random(); w=where(); n=L.execute(f'SELECT COUNT(*) FROM a WHERE {w}').fetchone()[0]
    if m<.5:
        if n>N*.4: return
        st=R.choice(['x = x + 1','y = y + 1, x = x','z = z - 3','x = y, y = x','w = NULL',"t = 'k777'",'y = 0','x = x + 1, y = y + 1'])
        if k and ('k777' in st) and n>500: return
        q=f'UPDATE {{}} SET {st} WHERE {w}'
    elif m<.75:
        if n>N*.1: return
        q=f'DELETE FROM {{}} WHERE {w}'
    else:
        rows=[row(i) for i in range(nid,nid+R.choice([1,50,900]))]; nid+=len(rows); insert(rows); cnt[2]+=1; return
    cnt[2]+=1; rc=L.execute(q.format('a')).rowcount
    for v in V:
        r=k(q.format(v))
        if r[2]: print('DML',q.format(v)[:300],r[2]); raise SystemExit(finish())
        if r[1].split()[-1]!=str(rc): diff(q.format(v),v,[rc],[r[1]])
def full(l=None,cc=None):
    want=[tuple(None if z is None else str(z) for z in r) for r in (l or L).execute('SELECT * FROM a ORDER BY id').fetchall()]
    for v in V:
        r,_,e=k(f'SELECT {C} FROM {v} ORDER BY id',cc)
        if [tuple(z) for z in r]!=want: diff('FULL '+str(e),v,[x for x in want if x not in set(map(tuple,r))],[x for x in r if tuple(x) not in set(want)],'SNAP' if cc else ''); 
def finish(): print('seed',seed,conf,'queries',cnt[0],'diffs',cnt[1],'dml',cnt[2],'rows',L.execute('SELECT COUNT(*) FROM a').fetchone()[0],'dom',XD,YD,ZD); [print('   refused',n,e) for e,n in sorted(ref.items(),key=lambda z:-z[1])[:6]]; s.stop(); s.clean()
t0=time.time(); snap=None; intx=False
while time.time()-t0<SECS and cnt[1]<15:
    r=R.random()
    if r<.02 and not intx: k('BEGIN'); L.execute('BEGIN'); intx=True
    elif r<.05 and intx:
        o=R.choice(['COMMIT','ROLLBACK']); ok(o); L.execute(o); intx=False
    elif r<.07 and not intx and not snap: k('BEGIN ISOLATION LEVEL REPEATABLE READ',c2); k('SELECT id FROM a WHERE id = 1',c2); snap=sqlite3.connect(':memory:'); L.backup(snap)
    elif r<.085 and snap: full(snap,c2); k('COMMIT',c2); snap=None
    elif r<.16: dml()
    elif r<.3: join()
    elif r<.45 and snap: query(snap,c2)
    elif r<.46 and not intx and not snap: v=R.choice('bhe'); n=R.choice(mine[v])[0]; e=k(R.choice(['REINDEX INDEX ','PURGE INDEX '])+n)[2]
    else: query()
if snap: full(snap,c2); k('COMMIT',c2)
if intx: ok('COMMIT'); L.execute('COMMIT')
full(); finish()
