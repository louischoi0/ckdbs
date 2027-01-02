"""Spilled values under snapshot readers: every string names its row and version, so a var-heap slot reused under a reader shows as a mismatch.
Suspended portals (max_rows) hold a snapshot while writers supersede, delete, re-insert, move keys and roll back."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5]); N=int(os.environ.get('N','300'))
s=Srv(f'sp{port}',cores,port,extra=os.environ.get('X','durability = relaxed'),frames=int(os.environ.get('FR','16384'))); c=s.c(); H='HEAP' if heap else 'BTREE'
def mk(i,v,big=False):
    L=9000 if big else (40,40,40,200)[v%4]
    return (f'<{i:06d}:{v:09d}>'*(L//18+1))[:L//18*18]
for d in [f'CREATE TABLE a (id int64 PRIMARY KEY, n int64, v int64, s varchar(16), t varchar(24), b varchar(16)) {H}','CREATE INDEX an ON a(n) COVERING (s, v)','CREATE INDEX ast ON a(s)','CREATE UNIQUE INDEX at ON a(t)','CREATE CABIN ON a(n)','CREATE CABIN ON a(b)']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
# n is the row's logical name (it survives a key move); v its version; s and t name (n, v); b repeats n
def vals(i,n,v): return f"({i},{n},{v},'{mk(n,v,n%37==0)}','T{n:05d}{mk(n,v)}','{('B%06d'%n)*6}')"
for i in range(0,N,20): c.q('INSERT INTO a VALUES '+','.join(vals((j+1)*10,j,1) for j in range(i,min(N,i+20))))
def w(c,rng,st,log,stop,ix):
    while not stop():
        r=rng.random(); n=rng.randrange(N); lvl=rng.choice(['',' ISOLATION LEVEL REPEATABLE READ'])
        try:
            c.q('BEGIN'+lvl)
            for _ in range(rng.randint(1,3)):
                n=rng.randrange(N); x=c.q(f'SELECT id, v, s, t FROM a WHERE n = {n} FOR UPDATE')
                if len(x)!=1: st['ROWS fu']+=1; log(f'ROWS fu n={n} {x}'); continue
                i,v,sv,tv=x[0]; ok(st,log,'forupdate',n,v,sv,tv); v+=1; r=rng.random()
                if r<.6:
                    y=c.q(f"UPDATE a SET v = {v}, s = '{mk(n,v,n%37==0)}', t = 'T{n:05d}{mk(n,v)}' WHERE id = {i} RETURNING v, s, t"); ok(st,log,'returning',n,*y[0])
                elif r<.8 or heap and r<.9:
                    y=c.q(f'DELETE FROM a WHERE id = {i} RETURNING v, s, t'); ok(st,log,'delret',n,*y[0]); c.q('INSERT INTO a VALUES '+vals(rng.randint(10**7,10**12) if heap else i,n,v))
                elif r<.9: c.q(f"UPDATE a SET id = {rng.randint(1,N*12)}, v = {v}, s = '{mk(n,v,n%37==0)}', t = 'T{n:05d}{mk(n,v)}' WHERE id = {i}")
                else: c.q(f"INSERT INTO a VALUES {vals(rng.randint(10**7,10**12),n,v).replace(mk(n,v)+chr(39)+','+chr(39)+'B','@').replace('@',mk(n,v)+chr(39)+','+chr(39)+'B')} ON CONFLICT (id) DO NOTHING") if 0 else c.q(f"UPDATE a SET v = v + 1, s = '{mk(n,v,n%37==0)}', t = 'T{n:05d}{mk(n,v)}' WHERE n = {n}")
            c.q('ROLLBACK' if rng.random()<.3 else 'COMMIT'); st['w']+=1
        except E as e: st['werr '+short(e)]+=1; c.rb()
def ok(st,log,path,n,v,sv,tv):
    if sv is not None and sv!=mk(n,v,n%37==0): st['BADS '+path]+=1; log(f'BADS {path} n={n} v={v} s={str(sv)[:60]!r} len={len(str(sv))}')
    if tv is not None and tv!=f'T{n:05d}{mk(n,v)}': st['BADT '+path]+=1; log(f'BADT {path} n={n} v={v} t={str(tv)[:60]!r}')
paths={'scan':'SELECT n, v, s, t FROM a','idx':f'SELECT n, v, s, t FROM a WHERE n BETWEEN 0 AND {N}','cabin':'SELECT n, v, s, t FROM a WHERE n IN (0,1,2,3,4,5,6,7,8,9,10,37)','ordn':'SELECT n, v, s, t FROM a ORDER BY n DESC LIMIT 1000',
 'ords':'SELECT n, v, s, t FROM a ORDER BY s LIMIT 1000','sort':'SELECT n, v, s, t FROM a ORDER BY v, s','idesc':'SELECT n, v, s, t FROM a ORDER BY id DESC LIMIT 1000','grp':'SELECT n, MAX(v), MIN(s), MAX(t) FROM a GROUP BY n','grs':'SELECT n, v, s, t FROM a GROUP BY n, v, s, t',
 'join':'SELECT x.n, y.v, x.s, y.t FROM a AS x JOIN a AS y ON y.n = x.n','dist':'SELECT DISTINCT n, v, s, t FROM a','cab2':"SELECT n, v, s, t FROM a WHERE b = '"+'B000003'*6+"'"}
want={k:N for k in paths}; want['cabin']=12; want['cab2']=1
def r(c,rng,st,log,stop,ix):
    import kwp as K
    while not stop():
        lvl=rng.choice(['auto','REPEATABLE READ','RO']); 
        try:
            if lvl!='auto': c.q('BEGIN ISOLATION LEVEL REPEATABLE READ'+(' READ ONLY' if lvl=='RO' else ''))
            base={}
            for _ in range(1 if lvl=='auto' else 4):
                n=rng.choice(list(paths)); mr=rng.choice([0,0,7,50]); rows=[]
                if mr==0: rows=c.q(paths[n])
                else:
                    f,raw,_,_=slow(c.k,paths[n],mr,rng)
                    for x in raw: rows.append([int.from_bytes(x[0],'little',signed=True),int.from_bytes(x[1],'little',signed=True),x[2].decode('latin1'),x[3].decode('latin1')])
                st['read']+=1; st['rows']+=len(rows); tag=f'{n}/{lvl}/{"portal" if mr else "whole"}'
                for x in rows: ok(st,log,tag,*x)
                ns=[x[0] for x in rows]
                if len(ns)!=want[n] or len(set(ns))!=want[n]: st['ROWS '+tag]+=1; log(f'ROWS {tag} {len(ns)} {len(set(ns))} want {want[n]} dup={[k for k,z in collections.Counter(ns).items() if z>1][:5]}')
                for x in rows:
                    if base.setdefault(x[0],x[1])!=x[1]: st['RRVER '+tag]+=1; log(f'RRVER {tag} n={x[0]} {base[x[0]]} {x[1]}'); break
                time.sleep(rng.random()*.02)
            if lvl!='auto': c.q('COMMIT')
        except E as e: st['rderr '+short(e)]+=1; c.rb()
        except K.KwpError as e: st['rderr '+short(e)]+=1; c.rb()
def slow(k,sql,mr,rng):
    """a suspended portal, pausing between the continues; CLOSE and SYNC only after the end (kwp.execute pipelines them, which ends the portal at its first suspend)"""
    K=kwp; f=K.frame; b=K._Writer().s('pp').s('').u16(0).take()
    k.sock.sendall(f(K.C_PARSE,K._Writer().s('').text(sql).take())+f(K.C_BIND,b)+f(K.C_EXECUTE,K._Writer().s('pp').u32(mr).take()))
    fields=[]; rows=[]; err=None
    while True:
        t,_,p=k._recv_frame()
        if t==K.S_ROW_DESC: fields=k._row_desc(p)
        elif t==K.S_ROW_BATCH: rows.extend(k._row_batch(p,len(fields)))
        elif t==K.S_PORTAL_SUSPENDED:
            if rng.random()<.3: time.sleep(rng.random()*.02)
            k._send(K.C_CONTINUE,K._Writer().s('pp').u32(mr).take())
        elif t==K.S_ERROR: err=k._error(p); break
        elif t==K.S_COMPLETE: break
    k.sock.sendall(f(K.C_CLOSE,K._Writer().u8(2).s('pp').take())+f(K.C_SYNC))
    while k._recv_frame()[0]!=K.S_READY: pass
    if err: raise err
    return fields,rows,'',0
st,logs,n=run(port,secs,[[w]*4,[r]*2,[r]*2],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:10]: print(l[:700])
t=collections.Counter(); L=[]
for p,q in paths.items():
    x=c.q(q)
    for z in x: ok(t,L.append,'final '+p,*z)
    if len(x)!=want[p]: L.append(f'FINAL ROWS {p} {len(x)}')
print('final',L[:5] or 'ok'); s.stop()
