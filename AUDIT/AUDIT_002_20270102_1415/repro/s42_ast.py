"""Assertions and Transitions under upserts, key moves, templates, multi-row writes, aborts; read-your-writes and monotonic reads beside them."""
from h42 import *
cores=int(sys.argv[1]); secs=float(sys.argv[2]); seed=int(sys.argv[3]); heap=sys.argv[4]=='heap'; port=27200+int(sys.argv[5])
s=Srv(f'ast{port}',cores,port,extra=os.environ.get('X','durability = relaxed')); c=s.c(); H='HEAP' if heap else 'BTREE'
CB,SB=8,100
for d in [f'CREATE TABLE q (id int64 PRIMARY KEY, g int64, w int64, n int64) {H}','CREATE INDEX qg ON q(g)','CREATE UNIQUE INDEX qn ON q(n)','CREATE CABIN ON q(g)','CREATE CABIN ON q (g = 1 AND w > 10)','CREATE CABIN ON q (w > 15)',
 f'CREATE ASSERTION qc ON q GROUP BY (g) CHECK COUNT(*) <= {CB}',f'CREATE ASSERTION qs ON q GROUP BY (g) CHECK SUM(w) <= {SB}',
 f"CREATE TABLE o (id int64 PRIMARY KEY, st varchar(16), h int64, fin int64) {H}",'CREATE INDEX os ON o(st)',
 "CREATE TRANSITION ot ON o(st) ON INSERT ('N') ON UPDATE ('N' => 'C', 'C' => 'F', 'F' => 'N', 'N' => 'X') ON DELETE FROM ('X','F')",
 f'CREATE TABLE y (id int64 PRIMARY KEY, v int64, k int64) {H}','CREATE INDEX yv ON y(v)','CREATE INDEX yk ON y(k) COVERING (v)','CREATE CABIN ON y(k)',
 'CREATE TEMPLATE qa (i int64, g int64, w int64) AS INSERT INTO q VALUES ($i, $g, $w, $i); UPDATE q SET w = w + 1 WHERE id = $i; END',
 'CREATE TEMPLATE qm (a int64, b int64, w int64) AS UPDATE q SET g = $b WHERE g = $a AND w < $w; END']:
    r=c.try_(d)
    if 'ERR' in str(r): print(d,r)
# 'h' counts accepted moves of st; N=0,C=1,F=2 mod 3 from a start at 0, so (h mod 3) names st unless X
S=40; c.q('INSERT INTO y VALUES '+','.join(f'({i},0,{i%5})' for i in range(1,S+1)))
def w(c,rng,st,log,stop,ix):
    seq=10**6*(ix+1); order={'N':'C','C':'F','F':'N'}
    while not stop():
        r=rng.random(); seq+=1; g,g2=rng.randint(0,3),rng.randint(0,3); op='?'; i=rng.randint(1,12)
        try:
            auto=rng.random()<.5
            if not auto: c.q('BEGIN'+rng.choice(['',' ISOLATION LEVEL REPEATABLE READ']))
            for _ in range(1 if auto else rng.randint(1,3)):
                r=rng.random(); seq+=1; g,g2=rng.randint(0,3),rng.randint(0,3); i=rng.randint(1,12); wt=rng.randint(1,30)
                if r<.12: op='ins'; c.q(f'INSERT INTO q VALUES ({seq},{g},{wt},{seq})')
                elif r<.22: op='ups'; c.q(f'INSERT INTO q VALUES ({i},{g},{wt},{seq}) ON CONFLICT (id) DO UPDATE SET g = EXCLUDED.g, w = EXCLUDED.w')
                elif r<.30: op='upsn'; c.q(f'INSERT INTO q VALUES ({seq},{g},{wt},{i}) ON CONFLICT (n) DO UPDATE SET g = {g2}, w = w + 1')
                elif r<.34: op='not'; c.q(f'INSERT INTO q VALUES ({i},{g},{wt},{seq}),({seq},{g2},{wt},{seq+500000}) ON CONFLICT DO NOTHING')
                elif r<.42: op='upd'; c.q(f'UPDATE q SET g = {g2}, w = {wt} WHERE g = {g} AND w < {wt}')
                elif r<.47: op='updw'; c.q(f'UPDATE q SET w = w + 1 WHERE id >= {i}')
                elif r<.53 and not heap: op='mv'; c.q(f'UPDATE q SET id = {rng.choice([rng.randint(1,12),seq])}, g = {g2} WHERE id = {i}')
                elif r<.62: op='del'; c.q(f'DELETE FROM q WHERE {rng.choice([f"g = {g} AND w > {wt}",f"id = {i}",f"g = {g}"])}')
                elif r<.68: op='qa' ; (c.q(f'CALL qa({seq},{g},{wt})') if auto else None)
                elif r<.72: op='qm'; (c.q(f'CALL qm({g},{g2},{wt})') if auto else None)
                elif r<.78: op='oi'; c.q(f"INSERT INTO o VALUES ({i},'N',0,0)")
                elif r<.90: # blind move: the engine alone must refuse a wrong edge
                    op='om'; f=rng.choice('NCF'); c.q(f"UPDATE o SET st = '{order[f]}', h = h + 1 WHERE "+rng.choice([f"id = {i} AND st = '{f}'",f"st = '{f}' AND id = {i}",f"st = '{f}'"]))
                elif r<.94: op='ob'; c.q(f"UPDATE o SET st = 'C' WHERE id = {i} AND h < 0")
                elif r<.96: op='ox'; c.q(f"UPDATE o SET st = 'X' WHERE id = {i}")
                else: op='od'; c.q(f'DELETE FROM o WHERE id = {i}')
                st['op '+op]+=1
            if not auto: c.q('ROLLBACK' if rng.random()<.3 else 'COMMIT')
        except E as e: st[f'err {op} '+short(e)[:60]]+=1; c.rb()
def chk(c,st,log,tag):
    c.q('BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY'); st['chk']+=1
    full=sorted(c.q('SELECT id, g, w, n FROM q')); by=sorted(sum((c.q(f'SELECT id, g, w, n FROM q WHERE g = {g}') for g in range(4)),[])); ix=sorted(c.q('SELECT id, g, w, n FROM q WHERE g BETWEEN 0 AND 3'))
    if by!=full or ix!=full: st['MIS q']+=1; log(f'MISQ {tag} full={full} cabin={by} ix={ix}')
    for q,f in (('g = 1 AND w > 10',lambda z:z[1]==1 and z[2]>10),('w > 15',lambda z:z[2]>15),('g = 2 OR w > 20',lambda z:z[1]==2 or z[2]>20),('g IN (0,3) AND w > 5',lambda z:z[1] in(0,3) and z[2]>5)):
        x=sorted(c.q('SELECT id, g, w, n FROM q WHERE '+q)); y=[z for z in full if f(z)]
        if x!=y: st['MIS pred '+q]+=1; log(f'MISPRED {tag} {q} got={x} want={y}')
    if len({z[0] for z in full})!=len(full) or len({z[3] for z in full})!=len(full): st['DUP q']+=1; log(f'DUPQ {tag} {full}')
    for g in range(4):
        x=[z for z in full if z[1]==g]
        if len(x)>CB or sum(z[2] for z in x)>SB: st['ASSERT q']+=1; log(f'ASSERTQ {tag} g={g} n={len(x)} sum={sum(z[2] for z in x)}')
    o=sorted(c.q('SELECT id, st, h FROM o')); oi=sorted(sum((c.q(f"SELECT id, st, h FROM o WHERE st = '{x}'") for x in 'NCFX'),[]))
    if o!=oi: st['MIS o']+=1; log(f'MISO {tag} {o} {oi}')
    for z in o:
        if z[1]!='X' and 'NCF'[z[2]%3]!=z[1]: st['TRANS']+=1; log(f'TRANS {tag} {z}')
    c.q('COMMIT')
def r(c,rng,st,log,stop,ix):
    while not stop():
        try: chk(c,st,log,'run')
        except E as e: st['rderr '+short(e)]+=1; c.rb()
def ryw(c,rng,st,log,stop,ix):
    """owns one row; its own acknowledged commit is seen by its next statement through every path; others' never go backward"""
    own=ix//100*10+ix%10+1; v=0; seen={}
    while not stop():
        dur=rng.choice(['RELAXED','GROUP','STRICT'] if os.environ.get('SYNC') else ['RELAXED']); v+=1
        try:
            if rng.random()<.5: c.q(f'UPDATE y SET v = {v} WHERE id = {own}')
            else:
                c.q(f'BEGIN DURABILITY {dur}'); c.q(f'UPDATE y SET v = {v} WHERE id = {own}'); 
                if rng.random()<.2: c.q('ROLLBACK'); v-=1
                else: c.q('COMMIT')
        except E as e: st['ryw err '+short(e)]+=1; c.rb(); v-=1; continue
        q=rng.choice([f'SELECT id, v FROM y WHERE id = {own}','SELECT id, v FROM y',f'SELECT id, v FROM y WHERE k = {own%5}',f'SELECT id, v FROM y WHERE k BETWEEN 0 AND 4',f'SELECT id, v FROM y WHERE v = {v}','SELECT id, v FROM y ORDER BY v DESC LIMIT 100'])
        m=dict(map(tuple,c.q(q))); st['ryw']+=1
        if m.get(own,0)!=v: st['RYW']+=1; log(f'RYW own={own} v={v} got={m.get(own)} {q}')
        for k,x in m.items():
            if x<seen.get(k,0): st['BACKWARD']+=1; log(f'BACK id={k} {seen[k]}->{x} {q}')
            seen[k]=max(x,seen.get(k,0))
st,logs,n=run(port,secs,[[w]*3+[ryw],[w]*3+[ryw],[r,ryw]],seed)
for k,v in sorted(st.items()): print(v,k)
for l in logs[:8]: print(l[:1200])
L=[]; t=collections.Counter(); chk(c,t,L.append,'final'); print('final',L or 'ok')
have={z[0]:z[1:] for z in c.q('SELECT g, COUNT(*), SUM(w) FROM q GROUP BY g')}
for g in range(4):
    n,w_=have.get(g,[0,0]); room=min(CB-n,SB-w_); k=0; err=''
    while k<CB+2:
        x=c.try_(f'INSERT INTO q VALUES ({900000000+g*100+k},{g},1,{900000000+g*100+k})')
        if 'ERR' in str(x): err=x; break
        k+=1
    print('ok room' if k==room else '*** ASSERT ROOM','g',g,'have',n,w_,'admitted',k,'expected',room,str(err)[:90])
s.stop()
