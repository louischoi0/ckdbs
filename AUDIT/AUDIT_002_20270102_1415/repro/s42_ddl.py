"""Online CREATE INDEX under writers, then index against scan; ADD/DROP COLUMN beside prepared statements."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5])
alter='alter' in sys.argv[6:]; N=int(os.environ.get('N','3000'))
s=Srv(f'ddl{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c(); H='HEAP' if heap else 'BTREE'
r=c.try_(f'CREATE TABLE a (id int64 PRIMARY KEY, k int64, v int64, w int64, s varchar(16)) {H} SPARE 12'); print(r)
for i in range(0,N,100): c.q('INSERT INTO a VALUES '+','.join(f"({(j+1)*10},{j%50},100,{j},'{'q'*(j%60)}{j}')" for j in range(i,i+100)))
W=['id','k','v','w']
def w(c,rng,st,log,stop,ix):
    names={'u1':'UPDATE a SET k = ? WHERE id = ?','u2':'UPDATE a SET v = v + ? WHERE id = ?','d':'DELETE FROM a WHERE id = ?','sel':'SELECT id, k, v, w FROM a WHERE id = ?','i':f"INSERT INTO a (id, k, v, w, s) VALUES (?, ?, ?, ?, 'n{ix}')"}
    for n,q in names.items(): c.prep(n,q)
    while not stop():
        a=10*rng.randint(1,N); b=10*rng.randint(1,N); m=rng.randint(1,9)
        try:
            r=rng.random(); tx=rng.random()<.6
            if r<.5 or not tx:
                if r<.6: c.x('u1',rng.randint(0,49),a)
                elif r<.8: x=c.x('sel',a); (x and (x[0][0]!=a or x[0][1] not in range(50))) and (log(f'SEL {a} {x}'),st.update(['BADSEL']))
                else: c.q(f"UPDATE a SET s = '{'r'*rng.randint(0,60)}' WHERE id = {a}")
            else:
                c.q('BEGIN')
                if r<.8: c.x('u2',-m,a); n1=c.aff; c.x('u2',m,b); ok=n1==c.aff
                else:
                    x=c.x('sel',a); ok=True
                    if x and not (c.x('d',a),c.aff)[1]==1: ok=False
                    elif x:
                        y=c.q(f'SELECT v FROM a WHERE id = {a}')
                        if y: log(f'DELVIS {a} {y}'); st['BADDEL']+=1
                        # v read before the delete's claim may be stale at READ COMMITTED: re-read by RETURNING is the insert's basis
                        ok=False if rng.random()<.0 else ok; z=x[0]; c.x('i',a,rng.randint(0,49),z[2],z[3]); st['reins']+=1; d=None
                        # a stale v would break the sum without an engine defect: guard by rollback unless FOR UPDATE was used
                        ok=False
                c.q('COMMIT' if ok and rng.random()<.8 else 'ROLLBACK')
            st['w']+=1
        except E as e: st['werr '+short(e)]+=1; c.rb()
def dele(c,rng,st,log,stop,ix):
    while not stop():
        a=10*rng.randint(1,N)
        try:
            c.q('BEGIN'); x=c.q(f'SELECT id, v, w FROM a WHERE id = {a} FOR UPDATE')
            if x: c.q(f'DELETE FROM a WHERE id = {a}'); c.q(f"INSERT INTO a (id, k, v, w, s) VALUES ({a if rng.random()<.5 else a+0}, {rng.randint(0,49)}, {x[0][1]}, {x[0][2]}, 'dd')")
            c.q(rng.choice(['COMMIT','COMMIT','ROLLBACK'])); st['di']+=1
        except E as e: st['derr '+short(e)]+=1; c.rb()
def cmpr(c,log,st,what):
    c.q('BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY')
    full=sorted(c.q('SELECT id, k, v, w FROM a'))
    for n,q in (('k','SELECT id, k, v, w FROM a WHERE k BETWEEN 0 AND 100'),('kin','SELECT id, k, v, w FROM a WHERE k IN ('+','.join(map(str,range(50)))+')'),('v','SELECT id, k, v, w FROM a WHERE v BETWEEN -1000000 AND 1000000'),('w','SELECT id, k, v, w FROM a WHERE w BETWEEN 0 AND 1000000')):
        x=sorted(c.q(q)); st['cmp']+=1
        if x!=full: st['BAD '+n+' '+what]+=1; log(f'BAD {what} {n} n={len(x)} of {len(full)} missing={[z for z in full if z not in x][:6]} extra={[z for z in x if z not in full][:6]}')
    if len(full)!=N or sum(z[2] for z in full)!=100*N: st['BADSUM']+=1; log(f'BADSUM {what} {len(full)} {sum(z[2] for z in full)}')
    c.q('COMMIT')
def ddl(c,rng,st,log,stop,ix):
    k=0
    while not stop():
        k+=1; col=rng.choice(['k','v','w']); nm=f'i{k}'
        try:
            q=f'CREATE INDEX {nm} ON a({col})'+rng.choice(['',' COVERING (v)' if col!='v' else ' COVERING (k)']); c.q(q); st['created']+=1
            cmpr(c,log,st,'after '+q.split('a(')[1]); time.sleep(rng.random()*.2); cmpr(c,log,st,'later')
            if rng.random()<.3: c.q(f'REINDEX INDEX {nm}'); cmpr(c,log,st,'reindexed'); st['reindexed']+=1
            c.q(f'DROP INDEX {nm}')
        except E as e:
            st['ddlerr '+short(e)]+=1; c.rb()
            try: c.q(f'DROP INDEX {nm}')
            except E: pass
def alt(c,rng,st,log,stop,ix):
    k=0
    while not stop():
        k+=1; time.sleep(rng.random()*.1)
        try:
            c.q(f'ALTER TABLE a ADD COLUMN z{k} int64 DEFAULT {k}' if rng.random()<.0 else f'ALTER TABLE a ADD COLUMN z{k} int64 NULL'); st['added']+=1
            x=c.q(f'SELECT id, z{k} FROM a WHERE z{k} IS NOT NULL')
            if x: st['BADADD']+=1; log(f'BADADD z{k} {x[:5]}')
            c.q(f'UPDATE a SET z{k} = {k} WHERE id = {10*rng.randint(1,N)}'); x=c.q(f'SELECT z{k} FROM a WHERE z{k} IS NOT NULL')
            if any(y!=[k] for y in x): st['BADZ']+=1; log(f'BADZ {k} {x[:5]}')
            c.q(f'ALTER TABLE a DROP COLUMN z{k}')
            if rng.random()<.4: c.q('PURGE DROPPED COLUMNS FROM a'); st['purged']+=1
        except E as e: st['alterr '+str(e)[:110]]+=1; c.rb()
g=[[w]*3,[w]*2+[dele]*2,[ddl]+([alt] if alter else [])]
st,logs,n=run(port,secs,g,seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:900])
L=[]; cmpr(c,L.append,collections.Counter(),'final'); print('final',L or 'ok')
s.stop()
