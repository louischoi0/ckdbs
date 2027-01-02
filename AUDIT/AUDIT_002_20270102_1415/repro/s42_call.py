"""Template carriage under contention: RETURNING SUM INTO over parked walks, queue pop, upsert carry."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5])
s=Srv(f'call{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c(); H='HEAP' if heap else 'BTREE'
R=int(os.environ.get('R','400')); G=4
for d in [f'CREATE TABLE s (id int64 PRIMARY KEY, g int64, amt int64, done int64, pad varchar(200)) {H}','CREATE INDEX sg ON s(g)',
 f'CREATE TABLE tot (id int64 PRIMARY KEY, t int64, n int64) {H}',f'CREATE TABLE q (id int64 PRIMARY KEY, tok int64) {H}',f'CREATE TABLE lg (id int64 PRIMARY KEY, item int64, tok int64, who int64) {H}',
 'CREATE TEMPLATE sw (g int64) AS UPDATE s SET done = done + 1 WHERE g = $g RETURNING SUM(amt) INTO $x; UPDATE tot SET t = t + $x, n = n + 1 WHERE id = 1; END',
 'CREATE TEMPLATE swr (a int64, b int64) AS UPDATE s SET done = done + 1 WHERE id >= $a AND id <= $b RETURNING SUM(amt) INTO $x; UPDATE tot SET t = t + $x, n = n + 1 WHERE id = 1; END',
 'CREATE TEMPLATE swf (g int64, z int64) AS UPDATE s SET done = done + 1 WHERE amt > $z AND g != $g RETURNING SUM(amt) INTO $x; UPDATE tot SET t = t + $x, n = n + 1 WHERE id = 1; END',
 'CREATE TEMPLATE pop (l int64, w int64) AS SELECT id, tok INTO $i, $t OPTIONAL FROM q WHERE id >= 1 ORDER BY id LIMIT 1 FOR UPDATE; DELETE FROM q WHERE id = $i; INSERT INTO lg VALUES ($l, $i, $t, $w); END',
 'CREATE TEMPLATE pop2 (l int64, w int64) AS SELECT id, tok INTO $i, $t OPTIONAL FROM q WHERE id >= 1 ORDER BY id LIMIT 1 FOR UPDATE; INSERT INTO lg VALUES ($l, $i, $t, $w); DELETE FROM q WHERE id = $i; END']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
for i in range(0,R,50): c.q('INSERT INTO s VALUES '+','.join(f"({j+1},{j%G},{j%97+1},0,'{'s'*(j%200)}')" for j in range(i,i+50)))
c.q('INSERT INTO tot VALUES (1,0,0)')
def w(c,rng,st,log,stop,ix):
    l=10**7*(ix+1)
    while not stop():
        r=rng.random(); l+=1; op='?'
        try:
            if r<.12: op='sw'; c.q(f'CALL sw({rng.randint(0,G-1)})')
            elif r<.24: op='swr'; a=rng.randint(1,R); c.q(f'CALL swr({a},{a+rng.randint(0,60)})')
            elif r<.30: op='swf'; c.q(f'CALL swf({rng.randint(0,G-1)},{rng.randint(1,90)})')
            elif r<.42: # single-row bumps in a transaction make the sweeps park mid-walk
                op='txb'; c.q('BEGIN'); i=rng.randint(1,R); x=c.q(f'UPDATE s SET done = done + 1 WHERE id = {i} RETURNING amt'); i=rng.randint(1,R); x+=c.q(f'UPDATE s SET done = done + 1 WHERE id = {i} RETURNING amt')
                c.q(f'UPDATE tot SET t = t + {sum(z[0] for z in x)} WHERE id = 1'); c.q(rng.choice(['COMMIT','COMMIT','ROLLBACK']))
            elif r<.65:
                op='push'; n=rng.randint(1,3); x=c.q('INSERT INTO q VALUES '+','.join(f'({rng.randint(1,1000000)},{l*10+z})' for z in range(n))+' RETURNING tok'); st['pushed']+=len(x)
            else: op='pop'; c.q(f'CALL {rng.choice(["pop","pop2"])}({l},{ix})')
            st['ok '+op]+=1
        except E as e: st[f'err {op} '+short(e)[:75]]+=1; c.rb()
def r(c,rng,st,log,stop,ix):
    while not stop():
        try:
            c.q('BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY')
            a=c.q('SELECT done, amt FROM s'); t=c.q('SELECT t FROM tot')[0][0]; st['chk']+=1
            if sum(z[0]*z[1] for z in a)!=t: st['BADSUM']+=1; log(f'BADSUM {sum(z[0]*z[1] for z in a)} {t}')
            lg=c.q('SELECT tok FROM lg'); qq=c.q('SELECT tok FROM q'); both=[z[0] for z in lg+qq]
            if len(both)!=len(set(both)): st['DUPTOK']+=1; log(f'DUPTOK {[k for k,v in collections.Counter(both).items() if v>1][:5]}')
            c.q('COMMIT')
        except E as e: st['rderr '+short(e)]+=1; c.rb()
st,logs,n=run(port,secs,[[w]*3,[w]*3,[w,r]],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:900])
a=c.q('SELECT done, amt FROM s'); t=c.q('SELECT t,n FROM tot')[0]; z_=sum(z[0]*z[1] for z in a); print('sum',z_,'tot',t,'ok' if z_==t[0] else '*** BAD')
b=c.q('SELECT COUNT(*) FROM lg')[0][0]+c.q('SELECT COUNT(*) FROM q')[0][0]; print('tokens',b,'pushed',st['pushed'],'ok' if b==st['pushed'] else '*** BAD')
s.stop()
