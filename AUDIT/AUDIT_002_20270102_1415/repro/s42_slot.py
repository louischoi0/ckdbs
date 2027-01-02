"""Dropped column, purge, ADD COLUMN in the freed slot: no session ever reads another column's bytes; prepared statements and old views beside it."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5]); N=int(os.environ.get('N','400'))
s=Srv(f'slot{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c(); H='HEAP' if heap else 'BTREE'
print(c.try_(f'CREATE TABLE a (id int64 PRIMARY KEY, v int64) {H} SPARE 2'))
for i in range(0,N,50): c.q('INSERT INTO a VALUES '+','.join(f'({j+1},0)' for j in range(i,i+50)))
# generation g's column is named z<g> and holds only g or NULL
def ddl(c,rng,st,log,stop,ix):
    g=0
    while not stop():
        g+=1
        for q,k in ((f'ALTER TABLE a ADD COLUMN z{g} int64 NULL','add'),(None,None),(f'ALTER TABLE a DROP COLUMN z{g}','drop'),('PURGE DROPPED COLUMNS FROM a','purge')):
            if q is None: time.sleep(rng.random()*.15); continue
            for _ in range(200):
                try: c.q(q); st[k]+=1; break
                except E as e: st[f'ddl {k} '+short(e)[:80]]+=1; time.sleep(.005)
                if stop(): return
def w(c,rng,st,log,stop,ix):
    g=1; names={}
    while not stop():
        i=rng.randint(1,N)
        try:
            cols=[r[0] for r in c.q('DESCRIBE a')] if 0 else None
            r=rng.random()
            if rng.random()<.05 or g is None:
                try: c.q(f'SELECT z{g or 1} FROM a WHERE id = 1')
                except E: 
                    for h in range((g or 1),(g or 1)+40):
                        if 'ERR' not in str(c.try_(f'SELECT z{h} FROM a WHERE id = 1')): g=h; break
            if r<.3: c.q(f'UPDATE a SET z{g} = {g} WHERE id = {i}'); st['setz']+=1
            elif r<.45: c.q(f'INSERT INTO a (id, v, z{g}) VALUES ({i+N*(1+rng.randint(0,3))}, 0, {g}) ON CONFLICT (id) DO UPDATE SET z{g} = EXCLUDED.z{g}'); st['ups']+=1
            elif r<.6:
                n=f'p{g}'
                if n not in names: c.prep(n,f'SELECT id, z{g} FROM a WHERE z{g} IS NOT NULL'); c.prep('u'+n,f'UPDATE a SET z{g} = ? WHERE id = ?'); names[n]=g
                for n in random.sample(list(names),min(3,len(names))):
                    try: bad=[z for z in c.x(n) if z[1]!=names[n]]; st['prd']+=1
                    except E: names.pop(n); continue
                    if bad: st['BADPREP']+=1; log(f'BADPREP {n} {bad[:5]}')
                    try: c.x('u'+n,names[n],i); st['pup']+=1
                    except E: pass
            else:
                old=rng.random()<.5
                if old: c.q('BEGIN ISOLATION LEVEL REPEATABLE READ'); c.q('SELECT COUNT(*) FROM a')
                for _ in range(4 if old else 1):
                    for h in (g,g+1,g+2):
                        x=c.try_(f'SELECT id, z{h} FROM a WHERE z{h} IS NOT NULL')
                        if 'ERR' in str(x)[:4]:
                            if old: break
                            continue
                        st['rd']+=1; g=max(g,h); bad=[z for z in x if z[1]!=h]
                        if bad: st['BADREAD']+=1; log(f'BADREAD z{h} old={old} {bad[:5]}')
                    if old: time.sleep(rng.random()*.05)
                if old: c.rb()
        except E as e: st['err '+short(e)[:80]]+=1; c.rb()
st,logs,n=run(port,secs,[[w]*3,[w]*3,[ddl]],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:600])
s.stop()
