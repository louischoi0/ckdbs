"""Kept parses, chains and writes: one statement run as literals, as a named prepared statement and as a
template's CALL, its values rebound many times, over three twins. usage: h41_kept.py SEED SECONDS"""
import sys,random,struct,time
from h41_srv import *
seed=int(sys.argv[1]); SECS=int(sys.argv[2]); R=random.Random(seed)
s=Srv(f'kept{seed}',port=27180+seed%15); c=s.c()
def k(sql):
    r,t,e=c.fetch(sql); return r,t,(str(e) if e else None)
def ok(sql):
    r=k(sql)
    if r[2]: raise SystemExit('SETUP '+sql[:300]+r[2])
    return r
T=['x','p','q']  # text, prepared, call
DIM='id int64 PRIMARY KEY, a int64 NOT NULL, b int64 NULL, i int32 NOT NULL, n int32 NULL, s varchar(16) NOT NULL, d decimal(10,2) NULL, t timestamp NULL'
def rowv(i): return f"({i}, {R.randint(0,6)}, {R.choice(['NULL',R.randint(0,6)])}, {R.randint(0,6)}, {R.choice(['NULL',R.randint(-3,6)])}, '{R.choice(['','a','b','a'*40,'z'*20])}', {R.choice(['NULL','1.25','2.00'])}, {R.choice(['NULL',chr(39)+'2026-10-01 00:00:00'+chr(39)])})"
rows=', '.join(rowv(i) for i in range(1,61))
for t in T:
    ok(f'CREATE TABLE {t} ({DIM}) SPARE 6'); ok(f'INSERT INTO {t} VALUES {rows}')
    ok(f'CREATE TABLE {t}e (w int32, o int64, v int64 NOT NULL, z int64 NULL, PRIMARY KEY (w BITS 6, o BITS 30))')
    ok(f'INSERT INTO {t}e VALUES '+', '.join(f'({w}, {o}, {(w*o)%7}, {o%3})' for w in range(1,5) for o in range(1,9)))
    ok(f'CREATE TABLE {t}h ({DIM}) HEAP'); ok(f'INSERT INTO {t}h VALUES {rows}')
# K key, L int64, I int32, S text, D decimal, W,O embedded, N limit
SEL=["SELECT id, a, b FROM {t} WHERE id = ?K AND id = ?K","SELECT id, a, b FROM {t} WHERE id = ?K AND a = ?L AND a = ?L","SELECT id, a FROM {t} WHERE id = ?K AND a BETWEEN ?L AND ?L","SELECT id, a FROM {t} WHERE id = ?K AND a >= ?L AND a <= ?L AND b = ?L",
"SELECT id, s FROM {t} WHERE id = ?K AND i = ?I","SELECT m.id, o.id, o.a FROM {t} AS m JOIN {t} AS o ON o.id = m.a WHERE m.id = ?K AND o.a = ?L","SELECT m.id, o.id FROM {t} AS m JOIN {t} AS o ON o.id = m.id WHERE m.id = ?K AND o.id = ?K","SELECT m.id, o.id FROM {t} AS m JOIN {t} AS o ON o.id = m.b WHERE m.id = ?K",
"SELECT id FROM {t} WHERE id IN (?K, ?K, ?K)","SELECT id, a FROM {t} WHERE id BETWEEN ?K AND ?K","SELECT id FROM {t} WHERE id > ?K AND id < ?K","SELECT id FROM {t} WHERE a = ?L","SELECT id FROM {t} WHERE a = ?L AND i IN (?I, ?I)","SELECT id FROM {t} WHERE a = ?L OR i = ?I","SELECT id FROM {t} WHERE (a = ?L AND i = ?I) OR (a = ?L AND i = ?I)","SELECT id FROM {t} WHERE a = ?L OR id = ?K",
"SELECT id FROM {t} WHERE a > ?L ORDER BY a, id LIMIT 3","SELECT id FROM {t} WHERE a = ?L ORDER BY id DESC LIMIT 2","SELECT id FROM {t} WHERE id < ?K ORDER BY id DESC LIMIT 4","SELECT id FROM {t} WHERE s = ?S","SELECT id FROM {t} WHERE s LIKE ?S","SELECT id FROM {t} WHERE id = ?K AND s = ?S","SELECT id FROM {t} WHERE d = ?D AND id > ?K","SELECT id FROM {t} WHERE b = ?L AND n = ?I",
"SELECT w, o, v FROM {t}e WHERE w = ?W AND o = ?O","SELECT w, o FROM {t}e WHERE w = ?W AND o BETWEEN ?O AND ?O","SELECT w, o FROM {t}e WHERE w = ?W","SELECT w, o FROM {t}e WHERE w = ?W AND o = ?O AND v = ?L","SELECT w, o FROM {t}e WHERE w IN (?W, ?W) AND o = ?O","SELECT w, o FROM {t}e WHERE o = ?O","SELECT w, o FROM {t}e WHERE w = ?W AND o > ?O ORDER BY w, o LIMIT 2","SELECT w, o FROM {t}e WHERE w BETWEEN ?W AND ?W",
"SELECT id, a FROM {t}h WHERE id = ?K AND a = ?L","SELECT id FROM {t}h WHERE id BETWEEN ?K AND ?K","SELECT id FROM {t}h WHERE id IN (?K, ?K)","SELECT id FROM {t}h WHERE a = ?L AND id = ?K",
"SELECT COUNT(*), SUM(a) FROM {t} WHERE id > ?K AND a != ?L","SELECT a, COUNT(*) FROM {t} WHERE i = ?I GROUP BY a","SELECT id FROM {t} WHERE EXISTS (SELECT e.w FROM {t}e AS e WHERE e.w = {t}.a AND e.o = ?O) AND id < ?K","SELECT id FROM {t} WHERE a IN (SELECT e.v FROM {t}e AS e WHERE e.w = ?W) AND b = ?L","SELECT id, a + ?L FROM {t} WHERE id = ?K","SELECT id FROM {t} WHERE ?L IS NULL AND id = ?K","SELECT id FROM {t} WHERE (?L IS NULL OR a = ?L) AND id < ?K","SELECT id FROM {t} WHERE ?L = a AND id > ?K","SELECT id, a FROM {t} WHERE id = ?K AND a = b","SELECT id FROM {t} WHERE id = ?K AND NOT (a = ?L)","SELECT id FROM {t} WHERE id = ?K AND a != ?L AND b > ?L"]
DML=["UPDATE {t} SET a = ?L, b = ?L WHERE id = ?K","UPDATE {t} SET a = a + ?L WHERE id = ?K AND a < 1000","UPDATE {t} SET b = ?L WHERE a = ?L","UPDATE {t} SET b = ?L WHERE a = ?L AND id = ?K","UPDATE {t} SET n = ?I, s = ?S WHERE id BETWEEN ?K AND ?K","UPDATE {t} SET b = CASE WHEN a = ?L THEN ?L ELSE b END WHERE id > ?K AND a != ?L","UPDATE {t} SET d = ?D, i = ?I WHERE id = ?K AND a = ?L AND a = ?L","UPDATE {t} SET b = a, a = ?L WHERE id IN (?K, ?K)","UPDATE {t} SET s = s || ?S WHERE id = ?K","UPDATE {t} SET b = ?L WHERE id > ?K AND id < ?K",
"UPDATE {t}e SET v = ?L WHERE w = ?W AND o = ?O","UPDATE {t}e SET z = z + ?L WHERE w = ?W","UPDATE {t}e SET v = v + ?L WHERE w = ?W AND o BETWEEN ?O AND ?O","UPDATE {t}e SET z = ?L WHERE o = ?O","UPDATE {t}e SET o = ?O WHERE w = ?W AND o = ?O","DELETE FROM {t}e WHERE w = ?W AND o = ?O","INSERT INTO {t}e VALUES (?W, ?O, ?L, ?L)","INSERT INTO {t}e VALUES (?W, ?O, ?L, 1 + ?L) ON CONFLICT DO NOTHING",
"DELETE FROM {t} WHERE id = ?K","DELETE FROM {t} WHERE id = ?K AND a = ?L","INSERT INTO {t} (id, a, b, i, s) VALUES (?K, ?L, ?L, ?I, ?S)","INSERT INTO {t} (id, a, b, i, s) VALUES (?K, ?L, ?L + 1, ?I, ?S) ON CONFLICT (id) DO UPDATE SET b = EXCLUDED.b","UPDATE {t} SET id = ?K WHERE id = ?K","UPDATE {t}h SET b = ?L, s = ?S WHERE id = ?K","UPDATE {t}h SET b = ?L WHERE a = ?L AND id > ?K","DELETE FROM {t}h WHERE id = ?K AND b = ?L","UPDATE {t} SET b = ?L WHERE id = ?K RETURNING a, b, a + b","UPDATE {t} SET b = ?L WHERE b = ?L"]
import re
TY={'K':'int64','L':'int64','I':'int32','S':'varchar','D':'decimal(10,2)','W':'int32','O':'int64'}
PT={'K':(4,0,'<q'),'L':(4,0,'<q'),'O':(4,0,'<q'),'I':(3,0,'<i'),'W':(3,0,'<i')}
def v(h):
    if R.random()<.04: return None
    if h=='K': return R.choice([R.randint(1,9),R.randint(1,64),R.randint(1,64),0,-1,2**52-1,2**52,2**63-1,-2**63] if R.random()<.25 else [R.randint(1,9),R.randint(1,64)])
    if h=='L': return R.randint(0,6) if R.random()<.93 else R.choice([-1,2**63-1,-2**63,2**52])
    if h=='I': return R.randint(-1,6)
    if h=='W': return R.randint(1,5) if R.random()<.9 else R.choice([0,-1,63,64,2**31-1])
    if h=='O': return R.randint(1,9) if R.random()<.9 else R.choice([0,-1,2**30-1,2**30,2**40])
    if h=='S': return R.choice(['','a','b','a'*40,'z'*20,'%','a%'])
    if h=='D': return R.choice([125,200,0])
def lit(h,x): return 'NULL' if x is None else "'"+x+"'" if h=='S' else f'{x/100:.2f}' if h=='D' else str(x)
def par(h,x):
    if h=='S': return (kwp.T_VARCHAR,0,None if x is None else x.encode())
    if h=='D': return (kwp.T_DECIMAL,(10<<8)|2,None if x is None else struct.pack('<q',x))
    o,m,f=PT[h]; return (o,m,None if x is None else struct.pack(f,x))
def holes(q): return re.findall(r'\?([KLISDWO])',q)
def text(q,t,vals):
    it=iter(vals); return re.sub(r'\?([KLISDWO])',lambda m:lit(m[1],next(it)),q.replace('{t}',t))
pn={}; tn={}; cnt={'sel':0,'dml':0,'diff':0,'call':0}; ref={}; CALLNO=set()
def prun(q,t,vals):
    n=pn.get((q,t))
    if n is None: n=pn[(q,t)]=f'k{len(pn)}'; 
    c=PC[int(n[1:])%2]
    try:
        if n not in done: c.prepare(n,re.sub(r'\?[KLISDWO]','?',q.replace('{t}',t))); done.add(n)
        f,r,tag,_=c.execute_prepared(n,[par(h,x) for h,x in zip(holes(q),vals)]); fn=[kwp.renderer_for(z) for z in f]
        return [[None if z is None else g(z) for g,z in zip(fn,y)] for y in r],tag,None
    except kwp.KwpError as e: return [],'',str(e)
done=set(); PC=[s.c(),s.c()]
def crun(q,vals):
    n=tn.get(q)
    if n is None:
        n=f't{seed}_{len(tn)}'; i=iter(range(99)); hs=holes(q)
        e=k(f"CREATE TEMPLATE {n} ("+', '.join(f'z{j} {TY[h]}' for j,h in enumerate(hs))+') AS '+re.sub(r'\?[KLISDWO]',lambda m:f'$z{next(i)}',q.replace('{t}','q'))+'; END')[2]
        tn[q]=n if not e else ''
        if e: ref['TEMPLATE '+e[:90]]=q
        n=tn[q]
    if not n: return None
    cnt['call']+=1
    return k(f"CALL {n}("+', '.join(lit(h,x) for h,x in zip(holes(q),vals))+')')
def full(t): return k(f'SELECT * FROM {t} ORDER BY id')[0],k(f'SELECT * FROM {t}e ORDER BY w, o')[0],k(f'SELECT * FROM {t}h ORDER BY id')[0]
def bad(kind,q,vals,a,b):
    cnt['diff']+=1
    if cnt['diff']<12: print('DIFF',kind,text(q,'x',vals),'\n   text',str(a)[:300],'\n   got ',str(b)[:300])
def ddl():
    global done
    for n in tn.values():
        if n: k(f'DROP TEMPLATE {n}')
    tn.clear(); z=R.random(); i=R.randint(0,10**9); o=R.choice([x for x in ('a','i','a, i','s, a','i, a, id')]); suf=R.choice(['','','h'])
    for t in T:
        if z<.5: e=k(f'CREATE INDEX z{i}{t} ON {t}{suf} ({o})')[2]; ix.setdefault(i,[]).append(f'z{i}{t}')
        elif z<.7 and ix: 
            j=min(ix); e=None; [k('DROP INDEX '+n) for n in ix[j]]; ix.pop(j); break
        elif z<.85: e=k(f'ALTER TABLE {t} ADD COLUMN y{i} int64 NULL')[2]
        else: e=k(f'CREATE CABIN ON {t} ({R.choice(["a","b"])})')[2]
        if e: ref['DDL '+e[:80]]=''
ix={}
t0=time.time(); it=0
pool=[(q,0) for q in SEL]+[(q,1) for q in DML]
while time.time()-t0<SECS and cnt['diff']<12:
    it+=1
    if it%150==0: ddl()
    act=[R.choice(pool) for _ in range(3)]
    for _ in range(R.randint(1,12)):
        q,w=R.choice(act); vals=[(v(h) or 'a') if 'LIKE' in q else v(h) for h in holes(q)]
        a=k(text(q,'x',vals)); b=prun(q,'p',vals); d=crun(q,vals); cnt['dml' if w else 'sel']+=1
        sa=sorted(map(repr,a[0]))
        if bool(a[2])!=bool(b[2]): bad('refusal prep '+str(a[2])+' / '+str(b[2]),q,vals,a,b)
        elif sa!=sorted(map(repr,b[0])) or (w and not a[1].startswith('INSERT') and a[1]!=b[1]): bad('prep',q,vals,a,b)
        if d is not None:
            if bool(a[2])!=bool(d[2]): bad('refusal call '+str(a[2])+' / '+str(d[2]),q,vals,a,d)
            elif not w and sa!=sorted(map(repr,d[0])): bad('call',q,vals,a,d)
        if w:
            if a[2]: ref[a[2][:60]]=''
            if it%2==0 or d is None:
                if d is None and not a[2]:
                    e=k(text(q,'q',vals))[2]
                fx=full('x')
                for t in 'pq':
                    ft=full(t)
                    if ft!=fx: bad('STATE '+t,q,vals,[x for x in sum(fx,[]) if x not in sum(ft,[])][:3],[x for x in sum(ft,[]) if x not in sum(fx,[])][:3]); cnt['diff']=99
    if it%40==0 and len(k('SELECT id FROM x')[0])<45:
        for i in range(1,61):
            r=rowv(i).replace('(','(',1)
            for t in T: k(f"INSERT INTO {t} (id, a, b, i, n, s, d, t) VALUES {r}")
print('seed',seed,cnt,'refusals',len(ref)); [print('   ',x,y[:120]) for x,y in list(ref.items())[:14]]
s.stop(); s.clean()
