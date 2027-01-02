"""Lost updates: counters bumped by eleven read-modify-write shapes; acknowledged commits == final value."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5]); N=int(os.environ.get('N','6'))
only=os.environ.get('ONLY','').split(',') if os.environ.get('ONLY') else None
s=Srv(f'cas{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c()
print(c.try_(f"CREATE TABLE t (id int64 PRIMARY KEY, k int64, v int64, n int64, c int64, pad varchar(40)) {'HEAP' if heap else 'BTREE'}"))
c.q('INSERT INTO t VALUES '+','.join(f"({i},{i+100},0,0,{i+500},'x')" for i in range(1,N+1)))
for i in range(200,1500): 
    if i%100==0: c.q('INSERT INTO t VALUES '+','.join(f"({j},{j+100},0,0,{j+500},'x')" for j in range(i,i+100)))
c.q('CREATE TABLE r (id int64 PRIMARY KEY, g int64)'); c.q('INSERT INTO r VALUES '+','.join(f'({i},{i+900})' for i in range(1,N+1)))
for d in ['CREATE UNIQUE INDEX uk ON t(k)','CREATE INDEX iv ON t(v)','CREATE INDEX ic ON t(c) COVERING (v)','CREATE INDEX inn ON t(n)','CREATE CABIN ON t(c)',
 'CREATE TEMPLATE inc (i int64) AS UPDATE t SET v = v + 1 WHERE id = $i; END',
 'CREATE TEMPLATE incc (i int64) AS SELECT v INTO $x FROM t WHERE id = $i FOR UPDATE; UPDATE t SET v = $x + 1 WHERE id = $i; END',
 'CREATE TEMPLATE incr (i int64) AS UPDATE t SET n = n + 0 WHERE id = $i RETURNING v INTO $x; UPDATE t SET v = $x + 1 WHERE id = $i; END',
 'CREATE TEMPLATE incu (i int64) AS SELECT v INTO $x FROM t WHERE k = $i FOR UPDATE; UPDATE t SET v = $x + 1 WHERE k = $i; END']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
def one(c,rng,name,i,u):
    aff=lambda: int(c.tag.split('rows=')[-1].split()[0].split(',')[0]) if 'rows=' in c.tag else c.tag
    if name=='key': c.q(f'UPDATE t SET v = v + 1 WHERE id = {i}'); return 1
    if name=='prep': c.x('inc',i); return 1
    if name=='uk': c.q(f'UPDATE t SET v = v + 1 WHERE k = {i+100}'); return 1
    if name=='idx': c.q(f'UPDATE t SET v = v + 1 WHERE c = {i+500}'); return 1
    if name=='or': c.q(f'UPDATE t SET v = v + 1 WHERE c = {i+500} OR k = {i+100}'); return 1
    if name=='upsert': c.q(f"INSERT INTO t VALUES ({i},0,0,0,0,'q') ON CONFLICT (id) DO UPDATE SET v = v + 1"); return 1
    if name=='upsk': c.q(f"INSERT INTO t VALUES ({u},{i+100},0,0,0,'q') ON CONFLICT (k) DO UPDATE SET v = v + 1"); return 1
    if name in('inc','incc','incr'): c.q(f'CALL {name}({i})'); return 1
    if name=='incu': c.q(f'CALL incu({i+100})'); return 1
    if name=='win': c.q(f'UPDATE t SET v = v + 1 WHERE id >= {i} AND id <= {i}'); return 1
    if name=='ufrom': return len(c.q(f'UPDATE t SET v = v + 1 FROM r WHERE r.id = t.id AND r.g = {i+900} RETURNING v'))
    if name=='usub': return len(c.q(f'UPDATE t SET v = v + 1 WHERE id IN (SELECT r.id FROM r WHERE r.g = {i+900}) RETURNING v'))
    if name=='uex': return len(c.q(f'UPDATE t SET v = v + 1 WHERE c = {i+500} AND EXISTS (SELECT 1 FROM r WHERE r.id = t.id) RETURNING v'))
    if name=='ueq': return len(c.q(f'UPDATE t SET v = (SELECT MAX(r.g) FROM r WHERE r.id = {i}) - {i+900} + v + 1 WHERE id = {i} RETURNING v')) if 0 else len(c.q(f'UPDATE t SET v = v + 1 WHERE id = (SELECT MAX(r.id) FROM r WHERE r.g = {i+900}) RETURNING v'))
    if name=='casv':   # CAS through the index on the moving value
        r=c.q(f'SELECT v FROM t WHERE id = {i}')[0][0]; x=c.q(f'UPDATE t SET v = {r+1} WHERE v = {r} AND id = {i} RETURNING v'); return len(x)
    if name=='casi':
        r=c.q(f'SELECT v FROM t WHERE id = {i}')[0][0]; x=c.q(f'UPDATE t SET v = {r+1} WHERE v = {r} AND c = {i+500} RETURNING v'); return len(x)
    # transactions
    iso=rng.choice(['READ COMMITTED','REPEATABLE READ'])
    if name=='rr': iso='REPEATABLE READ'
    c.q('BEGIN ISOLATION LEVEL '+iso)
    if name=='fu': r=c.q(f'SELECT v FROM t WHERE id = {i} FOR UPDATE')
    elif name=='fuk': r=c.q(f'SELECT v FROM t WHERE k = {i+100} FOR UPDATE')
    elif name=='fuc': r=c.q(f'SELECT v FROM t WHERE c = {i+500} FOR UPDATE')
    elif name=='fuo': r=c.q(f'SELECT v FROM t WHERE c = {i+500} OR k = {i+100} FOR UPDATE')
    elif name=='ful': r=c.q(f'SELECT v FROM t WHERE id >= {i} ORDER BY id LIMIT 1 FOR UPDATE')
    elif name=='fus': r=c.q(f"SELECT v FROM t WHERE k + 0 = {i+100} FOR UPDATE") if 0 else c.q(f"SELECT v FROM t WHERE k > {i+99} AND k < {i+101} FOR UPDATE")
    elif name=='rr': r=c.q(rng.choice([f'SELECT v FROM t WHERE id = {i}',f'SELECT SUM(v) FROM t WHERE c = {i+500}',f'SELECT v FROM t WHERE k = {i+100}']))
    elif name=='adv':
        c.q(f'LOCK ADVISORY 1, {i} WAIT 5000 MS'); r=c.q(rng.choice([f'SELECT v FROM t WHERE id = {i}',f'SELECT v FROM t WHERE k = {i+100}',f'SELECT SUM(v) FROM t WHERE c = {i+500}',f'SELECT MAX(v) FROM t WHERE c = {i+500}']))
    x=c.q(f'UPDATE t SET v = {r[0][0]+1} WHERE id = {i} RETURNING v')
    if rng.random()<.15: c.q('ROLLBACK'); return 0
    c.q('COMMIT'); return 1
names=['key','prep','uk','idx','or','upsert','upsk','inc','incc','incr','incu','win','casv','casi','fu','fuk','fuc','fuo','ful','fus','rr','ufrom','usub','uex','ueq']
if only: names=only
def w(c,rng,st,log,stop,ix):
    c.prep('inc','UPDATE t SET v = v + 1 WHERE id = ?'); j=0
    while not stop():
        # 'adv' needs every writer of the row to take the key: rows N/2+1..N are its own
        name=rng.choice(names+['adv','adv']) if not only else rng.choice(names); half=max(1,N//2)
        i=rng.randint(half+1,N) if name=='adv' else rng.randint(1,half)
        j+=1
        try: a=one(c,rng,name,i,10**7*(ix+1)+j); st[f'ack {i}']+=a; st['n '+name]+=a
        except E as e: st['err '+name+' '+short(e)]+=1; c.rb()
g=int(os.environ.get('TH','3'))
st,logs,n=run(port,secs,[[w]*g,[w]*g,[w]*g],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:900])
for i in range(1,N+1):
    v=c.q(f'SELECT v FROM t WHERE id = {i}')[0][0]; print('row',i,'final',v,'acked',st[f'ack {i}'],'ok' if v==st[f'ack {i}'] else '*** LOST/EXTRA')
s.stop()
