"""Uniqueness, key moves, upserts, FK, assertion: conserved tokens, snapshot checks, quiescent recheck."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5])
K=int(os.environ.get('K','12'))
s=Srv(f'uni{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c()
H='HEAP' if heap else 'BTREE'
for d in [f'CREATE TABLE u (id int64 PRIMARY KEY, k int64, v int64, pad varchar(60)) {H}','CREATE UNIQUE INDEX uk ON u(k)','CREATE INDEX uv ON u(v)',
 f'CREATE TABLE e (a int64, b int64, v int64, pad varchar(60), PRIMARY KEY (a, b)) HEAP' if heap else 'CREATE TABLE e (a int16, b int16, v int64, pad varchar(60), PRIMARY KEY (a, b)) BTREE','CREATE INDEX ev ON e(v)',
 f'CREATE TABLE p (id int64 PRIMARY KEY, v int64) {H}', f'CREATE TABLE ch (id int64 PRIMARY KEY, pid int64 REFERENCES p, v int64) {H}',*(['CREATE CABIN ON ch(pid)','CREATE CABIN ON u(k)','CREATE CABIN ON e(a)'] if os.environ.get('CAB') else ['CREATE INDEX cp ON ch(pid)']),
 f'CREATE TABLE q (id int64 PRIMARY KEY, g int64, w int64) {H}','CREATE INDEX qg ON q(g)','CREATE ASSERTION qc ON q GROUP BY (g) CHECK COUNT(*) <= 5','CREATE ASSERTION qs ON q GROUP BY (g) CHECK SUM(w) <= 50']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
c.q('INSERT INTO p VALUES '+','.join(f'({i},0)' for i in range(1,K+1)))
def fin(c,rng,st,d):
    """ends a transaction; d: token deltas counted only when committed"""
    if rng.random()<.25: c.q('ROLLBACK'); st['rb']+=1; return
    c.q('COMMIT')
    for k,v in d.items(): st[k]+=v
def w(c,rng,st,log,stop,ix):
    seq=10**7*(ix+1)
    while not stop():
        r=rng.random(); seq+=1; k=rng.randint(1,K); k2=rng.randint(1,K); i=rng.randint(1,K)
        iso=rng.choice(['',' ISOLATION LEVEL REPEATABLE READ']); pad='y'*rng.randint(0,50)
        op='?'; d={}
        try:
            auto=rng.random()<.5
            if not auto: c.q('BEGIN'+iso)
            for _ in range(1 if auto else rng.randint(1,3)):
                r=rng.random(); seq+=1; k=rng.randint(1,K); k2=rng.randint(1,K); i=rng.randint(1,2*K)
                def add(key,v): d[key]=d.get(key,0)+v
                if r<.10: op='ups-k'; c.q(f"INSERT INTO u VALUES ({seq},{k},1,'{pad}') ON CONFLICT (k) DO UPDATE SET v = v + 1"); add('U',1)
                elif r<.16: op='ups-id'; x=c.q(f"INSERT INTO u VALUES ({i},{1000+ix*100000+seq%90000},1,'{pad}') ON CONFLICT (id) DO UPDATE SET v = v + 1 RETURNING v"); add('U',len(x))
                elif r<.20: op='nothing'; x=c.q(f"INSERT INTO u VALUES ({seq},{k},1,'{pad}') ON CONFLICT (k) DO NOTHING RETURNING v"); add('U',len(x))
                elif r<.24: op='nothingid'; x=c.q(f"INSERT INTO u VALUES ({i},{1000+ix*100000+seq%90000},1,'{pad}') ON CONFLICT DO NOTHING RETURNING v"); add('U',len(x))
                elif r<.28: op='ins-u'; c.q(f"INSERT INTO u VALUES ({i},{k},1,'{pad}')"); add('U',1)
                elif r<.34: op='del-u'; x=c.q(f"DELETE FROM u WHERE {rng.choice([f'k = {k}',f'id = {i}',f'k >= {k} AND k <= {k+1}',f'k = {k} OR id = {i}'])} RETURNING v"); add('U',-sum(z[0] for z in x))
                elif r<.40: op='mvk'; c.q(f'UPDATE u SET k = {k2} WHERE k = {k}')
                elif r<.46 and not heap: op='mvid'; c.q(f'UPDATE u SET id = {rng.randint(1,2*K)} WHERE id = {i}')
                elif r<.50: op='ins-e'; c.q(f"INSERT INTO e VALUES ({k%4},{k2%4},1,'{pad}')"); add('E',1)
                elif r<.56: op='ups-e'; c.q(f"INSERT INTO e VALUES ({k%4},{k2%4},1,'{pad}') ON CONFLICT (a, b) DO UPDATE SET v = v + 1"); add('E',1)
                elif r<.60: op='del-e'; x=c.q(f'DELETE FROM e WHERE a = {k%4}'+rng.choice([f' AND b = {k2%4}',''])+' RETURNING v'); add('E',-sum(z[0] for z in x))
                elif r<.66: op='mv-e'; c.q(f'UPDATE e SET b = {k2%4} WHERE a = {k%4} AND b = {i%4}')
                elif r<.72: op='child'; c.q(f'INSERT INTO ch VALUES ({seq},{k},1)')
                elif r<.75: op='childmv'; c.q(f'UPDATE ch SET pid = {k} WHERE pid = {k2}')
                elif r<.765 and not heap: op='chid'; c.q(f'UPDATE ch SET id = {seq}, pid = {k2} WHERE id = (SELECT MAX(z.id) FROM ch AS z WHERE z.pid = {k})') if 0 else c.q(f'UPDATE ch SET v = v + 1 WHERE pid = {k}')
                elif r<.79: op='childdel'; c.q(f'DELETE FROM ch WHERE pid = {k}')
                elif r<.83: op='pdel'; c.q(f'DELETE FROM p WHERE id = {k}')
                elif r<.87: op='pins'; c.q(f'INSERT INTO p VALUES ({k},1) ON CONFLICT DO NOTHING')
                elif r<.89 and not heap: op='pmv'; c.q(f'UPDATE p SET id = {k2} WHERE id = {k}')
                elif r<.94: op='q-ins'; c.q(f'INSERT INTO q VALUES ({seq},{k%4},{rng.randint(1,20)})')
                elif r<.97: op='q-upd'; c.q(f'UPDATE q SET g = {k2%4}, w = {rng.randint(1,20)} WHERE g = {k%4} AND w < {rng.randint(1,20)}')
                else: op='q-del'; c.q(f'DELETE FROM q WHERE g = {k%4} AND w > {rng.randint(1,20)}')
                st['op '+op]+=1
            if auto:
                for a,b in d.items(): st[a]+=b
            else: fin(c,rng,st,d)
        except E as e: st[f'err {op} '+short(e)[:70]]+=1; c.rb()
def checks(c,log,st,tagx):
    def dup(name,sql,col):
        x=c.q(sql); ks=[tuple(z[:col]) for z in x]
        if len(ks)!=len(set(ks)): st['DUP '+name]+=1; log(f'DUP {tagx} {name} {sorted(x)}')
        return x
    a=dup('u-full-id','SELECT id, k, v FROM u',1); ks=[z[1] for z in a]
    if len(ks)!=len(set(ks)): st['DUP u.k']+=1; log(f'DUPK {tagx} {sorted(a,key=lambda z:z[1])}')
    b=dup('u-k','SELECT id, k, v FROM u WHERE k BETWEEN 0 AND 100000000000',1)
    b2=dup('u-v','SELECT id, k, v FROM u WHERE v BETWEEN 0 AND 100000000000',1)
    b3=c.q('SELECT id, k, v FROM u ORDER BY id DESC LIMIT 100000')
    f=dup('e-full','SELECT a, b, v FROM e',2); g=dup('e-v','SELECT a, b, v FROM e WHERE v BETWEEN 0 AND 100000000000',2)
    if c.__dict__.get('rr'):
        for n,x,y in(('u k',a,b),('u v',a,b2),('u desc',a,b3),('e',f,g)):
            if sorted(x)!=sorted(y): st['MISMATCH '+n]+=1; log(f'MIS {tagx} {n} {[z for z in x if z not in y][:5]} {[z for z in y if z not in x][:5]}')
    for n,sql in (('fk-ne','SELECT ch.id, ch.pid FROM ch WHERE NOT EXISTS (SELECT 1 FROM p WHERE p.id = ch.pid)'),):
        x=c.q(sql)
        if x: st['DANGLE '+n]+=1; log(f'DANGLE {tagx} {n} {x[:5]}')
    if c.__dict__.get('rr'):
        fu=c.q('SELECT id, pid FROM ch')
        for k in random.sample(range(1,K+1),4):
            x=sorted(c.q(f'SELECT id, pid FROM ch WHERE pid = {k}')); y=sorted(z for z in fu if z[1]==k)
            if x!=y: st['MISMATCH ch.pid']+=1; log(f'MISCH {tagx} {k} {x} {y}')
            x=c.q(f'SELECT id, k, v FROM u WHERE k = {k}'); y=[z for z in a if z[1]==k]
            if x!=y: st['MISMATCH u.k=']+=1; log(f'MISUK {tagx} {k} {x} {y}')
        x=sorted(c.q('SELECT a, b, v FROM e WHERE a IN (0,1,2,3)'))
        if x!=sorted(f): st['MISMATCH e.a']+=1; log(f'MISE {tagx} {x} {sorted(f)}')
    n1=c.q('SELECT COUNT(*), SUM(v) FROM ch')[0][0]; n2=c.q('SELECT COUNT(*) FROM ch JOIN p ON p.id = ch.pid')[0][0]
    if c.__dict__.get('rr') and n1!=n2: st['DANGLE join']+=1; log(f'DANGLEJ {tagx} {n1} {n2}')
    for z in c.q('SELECT g, COUNT(*), SUM(w) FROM q GROUP BY g'):
        if z[1]>5 or z[2]>50: st['ASSERT']+=1; log(f'ASSERT {tagx} {z}')
    return a,f
def r(c,rng,st,log,stop,ix):
    while not stop():
        try:
            c.rr=rng.random()<.7
            if c.rr: c.q('BEGIN ISOLATION LEVEL REPEATABLE READ'+rng.choice(['',' READ ONLY']))
            checks(c,log,st,'rr' if c.rr else 'auto'); st['checks']+=1
            if c.rr: c.q('COMMIT')
        except E as e: st['rderr '+short(e)]+=1; c.rb()
st,logs,n=run(port,secs,[[w]*3,[w]*3,[w]+[r]*2],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:900])
c.rr=False; L=[]; c.q('BEGIN ISOLATION LEVEL REPEATABLE READ'); c.rr=True; a,f=checks(c,L.append,collections.Counter(),'final'); c.q('COMMIT')
print('final checks',L or 'ok'); su=sum(z[2] for z in a); se=sum(z[2] for z in f)
print('tokens u',su,st['U'],'ok' if su==st['U'] else '*** BAD','e',se,st['E'],'ok' if se==st['E'] else '*** BAD')
# point reads against the scan
for z in a:
    for sql in(f'SELECT id, k, v FROM u WHERE k = {z[1]}',f'SELECT id, k, v FROM u WHERE id = {z[0]}'):
        x=c.q(sql)
        if x!=[z]: print('*** POINT',sql,x,z)
for z in f:
    x=c.q(f'SELECT a, b, v FROM e WHERE a = {z[0]} AND b = {z[1]}')
    if x!=[z]: print('*** POINT e',z,x)
# the assertion's admitted state against the rows
have={z[0]:z[1:] for z in c.q('SELECT g, COUNT(*), SUM(w) FROM q GROUP BY g')}
for g in range(4):
    n,w_=have.get(g,[0,0]); room=min(5-n,50-w_) ; k=0; err=''
    while k<7:
        x=c.try_(f'INSERT INTO q VALUES ({900000000+g*100+k},{g},1)')
        if 'ERR' in str(x): err=x; break
        k+=1
    if k!=room: print('*** ASSERT ROOM g',g,'have',n,w_,'admitted',k,'expected',room,err)
# every parent free of children can go, every parent with children cannot
for z in c.q('SELECT id FROM p'):
    kids=c.q(f'SELECT COUNT(*) FROM ch WHERE pid = {z[0]}')[0][0]; x=c.try_(f'DELETE FROM p WHERE id = {z[0]}')
    if ('ERR' in str(x))!=(kids>0): print('*** FK quiescent',z,kids,x)
s.stop()
