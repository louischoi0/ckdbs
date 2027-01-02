"""Bank sum read through every access path while balances, groups, flags and keys move."""
from h42 import *
N=int(os.environ.get('N','200')); T0=100*N
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5])
mv=len(sys.argv)>6 and 'move' in sys.argv[6]
s=Srv(f'bank{port}',cores,port,extra=os.environ.get('X',''),frames=int(os.environ.get('FR','16384')))
c=s.c()
kind='HEAP' if heap else 'BTREE'
print(c.try_(f'CREATE TABLE a (id int64 PRIMARY KEY, grp int64, bal int64, fa int64, fb int64, cab int64, tx int64, pad varchar(200)) {kind}'))
for i in range(0,N,50):
    r=c.try_('INSERT INTO a VALUES '+','.join(f"({j*10+10},{j%8},100,{j%2},{1-j%2},{j%4},0,'{'p'*(j%190)}')" for j in range(i,min(N,i+50))))
    if 'ERR' in str(r): print(r)
for d in ['CREATE INDEX ix_grp ON a(grp) COVERING (bal)','CREATE INDEX ix_bal ON a(bal)','CREATE INDEX ix_fa ON a(fa)','CREATE INDEX ix_fb ON a(fb)','CREATE INDEX ix_gb ON a(grp, bal)','CREATE CABIN ON a(cab)']:
    r=c.try_(d)
    if r!=[] : print(d,r)
print(c.try_('CREATE TEMPLATE tr (s int64, d int64, m int64) AS UPDATE a SET bal = bal - $m, tx = tx + 1 WHERE id = $s RETURNING bal INTO $x; UPDATE a SET bal = bal + $m, tx = tx + 1 WHERE id = $d RETURNING bal INTO $y; END'))
G='0,1,2,3,4,5,6,7'
paths={
 'full':('SELECT id, bal FROM a',1),
 'sum':('SELECT SUM(bal), COUNT(*) FROM a',0),
 'cnt':('SELECT COUNT(*), SUM(bal) FROM a WHERE bal > -100000000',2),
 'grpin':(f'SELECT id, bal FROM a WHERE grp IN ({G})',1),
 'cov':(f'SELECT SUM(bal), COUNT(*) FROM a WHERE grp IN ({G})',0),
 'covr':('SELECT SUM(bal), COUNT(*) FROM a WHERE grp BETWEEN 0 AND 7',0),
 'balr':('SELECT id, bal FROM a WHERE bal BETWEEN -1000000 AND 1000000',1),
 'balo':(f'SELECT id, bal FROM a WHERE bal BETWEEN -1000000 AND 1000000 ORDER BY bal LIMIT {N+50}',1),
 'balod':(f'SELECT id, bal FROM a ORDER BY bal DESC LIMIT {N+50}',1),
 'ido':(f'SELECT id, bal FROM a ORDER BY id LIMIT {N+50}',1),
 'idod':(f'SELECT id, bal FROM a ORDER BY id DESC LIMIT {N+50}',1),
 'gb':(f'SELECT id, bal FROM a WHERE grp BETWEEN 0 AND 7 ORDER BY grp, bal LIMIT {N+50}',1),
 'union':('SELECT id, bal FROM a WHERE fa = 1 OR fb = 1',1),
 'usum':('SELECT SUM(bal), COUNT(*) FROM a WHERE fa = 1 OR fb = 1',0),
 'cabin':('SELECT id, bal FROM a WHERE cab IN (0,1,2,3)',1),
 'gby':('SELECT grp, SUM(bal), COUNT(*) FROM a GROUP BY grp',3),
 'join':('SELECT x.id, y.bal FROM a AS x JOIN a AS y ON y.id = x.id',1),
 'joing':('SELECT x.id, x.bal FROM a AS x WHERE EXISTS (SELECT 1 FROM a AS y WHERE y.grp = x.grp AND y.id = x.id)',1),
}
if os.environ.get('SHOWPLAN'):
    for k,(q,_) in paths.items():
        c.try_(q); c.try_(q); print(k, str(c.try_('ANALYZE '+q))[:400])
def ev(mode,rows):
    if mode==1:
        ids=[r[0] for r in rows]; return sum(r[1] for r in rows),len(rows),len(set(ids))
    if mode==0: return rows[0][0],rows[0][1],rows[0][1]
    if mode==2: return rows[0][1],rows[0][0],rows[0][0]
    return sum(r[1] for r in rows),sum(r[2] for r in rows),sum(r[2] for r in rows)
OK=(T0,N,N)
def reader(c,rng,st,log,stop,i):
    names=list(paths)
    for n in names:
        try: c.prep('P'+n,paths[n][0])
        except E as e: log(f'prep {n} {e}')
    while not stop():
        lvl=rng.choice(['auto','auto','prep','REPEATABLE READ','RO'])
        if lvl in('auto','prep'):
            n=rng.choice(names)
            try:
                if lvl=='prep': rows=c.x('P'+n)
                else: rows=c.q(paths[n][0])
            except E as e: st['rderr '+short(e)]+=1; continue
            r=ev(paths[n][1],rows); st['read']+=1
            if r!=OK: st['BAD '+n+' '+lvl]+=1; log(f'BAD {lvl} {n} {r} want {OK} ids={sorted(x[0] for x in rows)[:400] if paths[n][1]==1 and r[1]!=N else ""}')
        else:
            try:
                c.q('BEGIN ISOLATION LEVEL REPEATABLE READ'+(' READ ONLY' if lvl=='RO' else ''))
                base=None
                for k in range(5):
                    n=rng.choice(names); rows=c.q(paths[n][0]); r=ev(paths[n][1],rows); st['read']+=1
                    if r!=OK: st['BAD '+n+' '+lvl]+=1; log(f'BAD {lvl} k={k} {n} {r}')
                    if paths[n][1]==1:
                        sr=sorted(rows)
                        if base and base[1]!=sr: st['BADRR '+n]+=1; log(f'BADRR {lvl} {base[0]} {n} diff {[x for x in sr if x not in base[1]][:5]} {[x for x in base[1] if x not in sr][:5]}')
                        base=base or (n,sr)
                c.q('COMMIT')
            except E as e: st['rderr '+short(e)]+=1; c.rb()
def writer(c,rng,st,log,stop,i):
    nid=1000000*(i+1)
    while not stop():
        k=rng.random(); a,b=[10*rng.randint(1,N) for _ in '12']
        m=rng.randint(1,30)
        try:
            if k<.25: c.q(f'CALL tr({a},{b},{m})')
            elif k<.40: c.q(f'UPDATE a SET fa = fb, fb = fa, tx = tx + 1 WHERE id = {a}')
            elif k<.48: c.q(f'UPDATE a SET grp = {rng.randint(0,7)}, cab = {rng.randint(0,3)} WHERE grp = {rng.randint(0,7)} AND id < {a}')
            elif k<.52: c.q(f'UPDATE a SET fa = fb, fb = fa WHERE fa = 1 OR fb = 1')
            else:
                c.q('BEGIN'+rng.choice([' ISOLATION LEVEL REPEATABLE READ','']))
                if k<.75:
                    c.q(f'UPDATE a SET bal = bal - {m}, grp = {rng.randint(0,7)} WHERE id = {a}'); n1=int(c.tag.split('=')[-1]) if '=' in c.tag else c.tag
                    c.q(f'UPDATE a SET bal = bal + {m}, cab = {rng.randint(0,3)} WHERE id = {b}'); n2=int(c.tag.split('=')[-1]) if '=' in c.tag else c.tag
                    if n1!=n2: c.rb(); st['oneside']+=1; continue
                elif k<.85 or not mv:
                    r=c.q(f'SELECT id, bal, fa, fb, grp, cab FROM a WHERE grp = {rng.randint(0,7)} FOR UPDATE')
                    if len(r)>1:
                        for x in r[:4]: c.q(f'UPDATE a SET bal = {r[0][1] if x is r[1] else r[1][1] if x is r[0] else x[1]}, cab = {rng.randint(0,3)} WHERE id = {x[0]}')
                elif k<.93:
                    nid+=1; r=c.q(f'DELETE FROM a WHERE id = {a} RETURNING id, grp, bal, fa, fb, cab')
                    if r: x=r[0]; c.q(f"INSERT INTO a VALUES ({a},{x[1]},{x[2]},{x[3]},{x[4]},{x[5]},7,'{'z'*rng.randint(0,190)}')")
                elif not heap:
                    c.q(f'UPDATE a SET id = {rng.choice([a+rng.randint(-9,9),b+rng.randint(-9,9)])} WHERE id = {a+rng.choice([0,0,0]+list(range(-9,10)))}')
                if rng.random()<.25: c.q('ROLLBACK'); st['rb']+=1
                else: c.q('COMMIT')
            st['w']+=1
        except E as e: st['werr '+short(e)]+=1; c.rb()
t=time.time()
st,logs,n=run(port,secs,[[writer]*3,[reader]*3,[writer]*2+[reader]*2],seed)
for k,v in sorted(st.items()): print(v,k)
print('logs',n); [print(l[:900]) for l in logs[:12]]
fin={k:ev(m,c.q(q)) for k,(q,m) in paths.items()}
print('FINAL', 'ok' if all(v==OK for v in fin.values()) else fin)
s.stop()
