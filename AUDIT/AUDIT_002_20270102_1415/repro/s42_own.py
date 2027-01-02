"""REPEATABLE READ is the BEGIN snapshot plus the transaction's own writes: a model of it against every access path, other sessions committing meanwhile."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5]); N=int(os.environ.get('N','120'))
s=Srv(f'own{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c(); H='HEAP' if heap else 'BTREE'
for d in [f'CREATE TABLE a (id int64 PRIMARY KEY, k int64, v int64, c int64, s varchar(16)) {H}','CREATE INDEX ak ON a(k)','CREATE INDEX av ON a(v) COVERING (k)','CREATE INDEX akv ON a(k, v)','CREATE CABIN ON a(c)','CREATE CABIN ON a (k = 1 AND v > 20)',f'CREATE TABLE b (id int64 PRIMARY KEY, x int64) {H}']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
for i in range(1,N+1): c.q(f"INSERT INTO a VALUES ({i*3},{i%6},{i%50},{i%4},'s{i}')")
c.q('INSERT INTO b VALUES '+','.join(f'({i},{i%6})' for i in range(1,13)))
COL='id, k, v, c'
def sess(c,rng,st,log,stop,ix):
    while not stop():
        hist=[]
        def q(x): hist.append(x); return c.q(x)
        try:
            q('BEGIN ISOLATION LEVEL REPEATABLE READ'); M={r[0]:r for r in q(f'SELECT {COL} FROM a')}
            for step in range(rng.randint(2,9)):
                k,k2,cc,v=rng.randint(0,5),rng.randint(0,5),rng.randint(0,3),rng.randint(0,49); i=rng.randint(1,3*N+20); r=rng.random()
                if r<.45:
                    op=rng.randrange(9); aff=None
                    if op==0: y=q(f'UPDATE a SET k = {k2}, v = {v} WHERE id = {i} RETURNING id'); e=[z for z in M if z==i]; f=lambda z:[z[0],k2,v,z[3]]
                    elif op==1: y=q(f'UPDATE a SET k = {k2} WHERE k = {k} AND v = {v} RETURNING id'); e=[z for z in M if M[z][1]==k and M[z][2]==v]; f=lambda z:[z[0],k2,z[2],z[3]]
                    elif op==2: y=q(f'UPDATE a SET c = {cc} WHERE id >= {i} AND id <= {i+6} RETURNING id'); e=[z for z in M if i<=z<=i+6]; f=lambda z:[z[0],z[1],z[2],cc]
                    elif op==3: y=q(f'UPDATE a SET v = v + 1, k = c WHERE v BETWEEN {v} AND {v+1} AND k = {k} RETURNING id'); e=[z for z in M if v<=M[z][2]<=v+1 and M[z][1]==k]; f=lambda z:[z[0],z[3],z[2]+1,z[3]]
                    elif op==4: y=q(f'DELETE FROM a WHERE id = {i} OR (k = {k} AND v = {v}) RETURNING id'); e=[z for z in M if z==i or M[z][1]==k and M[z][2]==v]; f=None
                    elif op==5:
                        y=[]; e=[]; z=q(f"INSERT INTO a VALUES ({i},{k},{v},{cc},'n') ON CONFLICT (id) DO UPDATE SET v = v + 100, c = EXCLUDED.c RETURNING {COL}")[0]; ins=[i,k,v,cc]; upd=[i,M[i][1],M[i][2]+100,cc] if i in M else None
                        # a row of the snapshot deleted since is no conflict: the insert arm is the documented answer
                        if z not in (ins,upd): st['UPS']+=1; log(f'UPS {z} {ins} {upd} {hist}')
                        M[i]=z
                    elif op==6 and not heap:
                        y=q(f'UPDATE a SET id = {i}, v = {v} WHERE id = {rng.choice(list(M)) if M else 1} RETURNING id'); src=int(hist[-1].split('WHERE id = ')[1].split()[0]); e=[src] if src==i else []; f=lambda z:[z[0],z[1],v,z[3]]
                        if src!=i:
                            if [z[0] for z in y]!=[i]: st['MOVE']+=1; log(f'MOVE {y} {hist}')
                            o=M.pop(src); M[i]=[i,o[1],v,o[3]]; y=[]
                    elif op==7: y=[]; e=[]; (q(f"INSERT INTO a VALUES ({i},{k},{v},{cc},'i')"),M.__setitem__(i,[i,k,v,cc]))
                    else: y=q(f'UPDATE a SET v = {v} WHERE id IN (SELECT b.id FROM b WHERE b.x = {k}) RETURNING id'); e=[z for z in M if z<=12 and z%6==k]; f=lambda z:[z[0],z[1],v,z[3]]
                    if sorted(z[0] for z in y)!=sorted(e): st[f'WSET {op}']+=1; log(f'WSET {y} want {e} {hist[-6:]}')
                    for z in e:
                        if f is None: M.pop(z)
                        else: M[z]=f(M[z])
                    st['wr']+=1
                else:
                    P=[('1=1',None,lambda z:True),(f'k = {k}',0,lambda z:z[1]==k),(f'v BETWEEN {v} AND {v+9}',0,lambda z:v<=z[2]<=v+9),(f'k = {k} AND v > {v}',0,lambda z:z[1]==k and z[2]>v),(f'c = {cc}',0,lambda z:z[3]==cc),(f'c IN (0,{cc})',0,lambda z:z[3] in(0,cc)),
                     (f'k = {k} OR v = {v}',0,lambda z:z[1]==k or z[2]==v),('k = 1 AND v > 20',0,lambda z:z[1]==1 and z[2]>20),(f'id = {i}',0,lambda z:z[0]==i),(f'id >= {i} AND id < {i+40}',0,lambda z:i<=z[0]<i+40),(f'id IN ({i},{i+1},{i+2},9)',0,lambda z:z[0] in(i,i+1,i+2,9))]
                    w,_,f=rng.choice(P); want=sorted(z for z in M.values() if f(z)); wh='' if w=='1=1' else ' WHERE '+w; form=rng.randrange(5)
                    if form==0: got=sorted(q(f'SELECT {COL} FROM a{wh}')); 
                    elif form==1: got=q(f'SELECT COUNT(*), SUM(v) FROM a{wh}'); want=[[len(want),sum(z[2] for z in want) if want else None]]
                    elif form==2:
                        o=rng.choice(['id','k, id','v DESC, id','id DESC']); L=rng.choice([1,3,20]); got=q(f'SELECT {COL} FROM a{wh} ORDER BY {o} LIMIT {L}'); key={'id':lambda z:z[0],'k, id':lambda z:(z[1],z[0]),'v DESC, id':lambda z:(-z[2],z[0]),'id DESC':lambda z:-z[0]}[o]; want=sorted(want,key=key)[:L]
                    elif form==3: got=sorted(q(f'SELECT b.id, a.id FROM b JOIN a ON a.k = b.x{" WHERE a."+w if wh and "OR" not in w and "AND" not in w else ""}')); W=want if wh and 'OR' not in w and 'AND' not in w else list(M.values()); want=sorted([j,z[0]] for j in range(1,13) for z in W if z[1]==j%6)
                    else: got=[[len(q(f'SELECT b.id FROM b WHERE EXISTS (SELECT 1 FROM a WHERE a.k = b.x AND a.c = {cc})'))]]; want=[[sum(1 for j in range(1,13) if any(z[1]==j%6 and z[3]==cc for z in M.values()))]]
                    st['rd']+=1
                    if got!=want: st['BAD']+=1; log(f'BAD got-want={[z for z in got if z not in want][:5]} want-got={[z for z in want if z not in got][:5]} n={len(got)}/{len(want)} HIST={hist[-8:]}')
            q('COMMIT' if rng.random()<.7 else 'ROLLBACK'); st['txn']+=1
        except E as e: st['err '+short(e)[:70]]+=1; c.rb()
st,logs,n=run(port,secs,[[sess]*3,[sess]*3,[sess]*3],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:1500])
s.stop()
