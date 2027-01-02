"""Distance searches against a Python exact order, and long values rewritten under open snapshots.
usage: h41_vec.py SEED SECONDS"""
import sys,random,struct,time,math
from h41_srv import *
seed=int(sys.argv[1]); SECS=int(sys.argv[2]); R=random.Random(seed); s=Srv(f'vec{seed}',port=27175+seed%5,extra=R.choice(['','buffer_pool_frames = 1024'])); c=s.c(); S=[s.c() for _ in range(3)]
def k(q,cc=None):
    r,t,e=(cc or c).fetch(q); return r,t,(str(e) if e else None)
bad=0; n=0
def diff(*a):
    global bad; bad+=1
    if bad<9: print('DIFF',*[str(x)[:420] for x in a],sep='\n   ')
DIM=R.choice([3,8]); 
def f32(x): return struct.unpack('<f',struct.pack('<f',x))[0]
def vec(): return [float(R.randint(-4,4)) for _ in range(DIM)]
def vt(v): return 'NULL' if v is None else "'["+', '.join(str(int(x)) for x in v)+"]'"
M={}
for t,p in (('v',''),('vi',' IN ROW')):
    for st in ('','HEAP'): 
        e=k(f'CREATE TABLE {t}{st} (id int64 PRIMARY KEY, g int32 NOT NULL, e vector({DIM}){p} NULL) {st}')[2]; assert not e,e
TB=['v','vi','vHEAP','viHEAP']
k('CREATE INDEX vg ON v (g)'); k('CREATE INDEX vg2 ON viHEAP (g)')
def ins(ids):
    rows=[(i,R.randint(0,5),vec() if R.random()>.1 else None) for i in ids]
    for t in TB:
        e=k(f'INSERT INTO {t} VALUES '+', '.join(f'({i}, {g}, {vt(v)})' for i,g,v in rows))[2]; assert not e,e
    for i,g,v in rows: M[i]=(g,v)
ins(range(1,701)); nid=701
FN={'l2_distance':lambda a,b:math.sqrt(sum((x-y)**2 for x,y in zip(a,b))),'inner_product':lambda a,b:sum(x*y for x,y in zip(a,b))}
# long values
LT=['l','lh']; VAL={}; snaps=[None]*3
for t,x in zip(LT,('','HEAP')): assert not k(f'CREATE TABLE {t} (id int64 PRIMARY KEY, s varchar(16) NULL, b bytea(32) NULL, n int32 NOT NULL) {x}')[2]
SZ=[0,1,12,13,14,15,28,29,30,100,4000,8100,8125,8126,8130,8140,8143,8144,8145,8150,8192,16200,16288,16289,20000,40000]
def longv():
    if R.random()<.1: return None
    z=max(0,R.choice(SZ)+R.choice([0,0,-1,1])); u=R.choice('abcdef')+str(R.randint(0,999))+'.'; return (u*(z//len(u)+1))[:z]
def longb():
    x=longv(); return None if x is None else x.encode().hex()
q_=lambda x:'NULL' if x is None else "'"+x+"'"
for i in range(1,41):
    a,b=longv(),longb(); VAL[i]=(a,b,i)
    for t in LT: e=k(f'INSERT INTO {t} VALUES ({i}, {q_(a)}, {q_(b)}, {i})')[2]; assert not e,e
def lcheck(cc,want,tag):
    global n
    for t in LT:
        r,_,e=k(f'SELECT id, s, b, n FROM {t} ORDER BY id',cc); n+=1
        g={int(a):(b,d,int(x)) for a,b,d,x in r}
        if e or g!=want: diff(tag+' '+t,e,[(i,want.get(i) and [len(z) if isinstance(z,str) else z for z in want[i]],g.get(i) and [len(z) if isinstance(z,str) else z for z in g[i]]) for i in set(want)|set(g) if want.get(i)!=g.get(i)][:4])
        i=R.randint(1,45); w=want.get(i); col=R.choice([0,1])
        if w and w[col] is not None and len(w[col])<20000:
            r,_,e=k(f"SELECT id FROM {t} WHERE {'sb'[col]} = {q_(w[col])} ORDER BY id",cc); n+=1
            x=[j for j,z in sorted(want.items()) if z[col]==w[col]]
            if e or [int(a[0]) for a in r]!=x: diff(tag+' eq '+t,e,x,r,len(w[col]))
t0=time.time()
while time.time()-t0<SECS and bad<9:
    for _ in range(6):
        q=vec(); f=R.choice(list(FN)); d=f=='inner_product'; lim=R.choice([1,3,10,50,2000]); off=R.choice([0,0,4]); w=R.choice(['',' WHERE g = 3',' WHERE id BETWEEN 50 AND 300',' WHERE g = 2 AND e IS NOT NULL',' WHERE g IN (1, 4)'])
        P={'':lambda i,g,v:True,' WHERE g = 3':lambda i,g,v:g==3,' WHERE id BETWEEN 50 AND 300':lambda i,g,v:50<=i<=300,' WHERE g = 2 AND e IS NOT NULL':lambda i,g,v:g==2 and v is not None,' WHERE g IN (1, 4)':lambda i,g,v:g in(1,4)}[w]
        want=sorted(((v is not None) if d else (v is None),0 if v is None else (-FN[f](v,q) if d else FN[f](v,q)),i) for i,(g,v) in M.items() if P(i,g,v))[off:off+lim]
        want=[i for _,_,i in want]
        for t in TB:
            r,_,e=k(f"SELECT id, {f}(e, {vt(q)}) AS dist FROM {t}{w} ORDER BY dist{' DESC' if d else ''}, id LIMIT {lim}"+(f' OFFSET {off}' if off else '')); n+=1
            if e or [int(x[0]) for x in r]!=want: diff(t,f,w,(lim,off),e,want[:12],[x[0] for x in r][:12])
            r2,_,e2=k(f"SELECT id FROM {t}{w} ORDER BY {f}(e, CAST({vt(q)} AS vector({DIM}))){' DESC' if d else ''}, id LIMIT {lim}"+(f' OFFSET {off}' if off else '')); n+=1
            if e2 or [int(x[0]) for x in r2]!=want: diff('layer '+t,f,w,(lim,off),e2,want[:12],[x[0] for x in r2][:12])
    m=R.random()
    if m<.3: ins(range(nid,nid+20)); nid+=20
    elif m<.7:
        i=R.randint(1,nid); v=vec(); 
        if i in M:
            M[i]=(M[i][0],v); [k(f'UPDATE {t} SET e = {vt(v)} WHERE id = {i}') for t in TB]
    else:
        g=R.randint(0,5); a=R.randint(1,nid); [k(f'DELETE FROM {t} WHERE g = {g} AND id BETWEEN {a} AND {a+30}') for t in TB]; M={i:x for i,x in M.items() if not(x[0]==g and a<=i<=a+30)}
    for _ in range(12):
        z=R.randrange(3)
        if snaps[z] is None:
            if R.random()<.5: k('BEGIN ISOLATION LEVEL REPEATABLE READ',S[z]); k('SELECT id FROM l WHERE id = 1',S[z]); snaps[z]=dict(VAL)
        elif R.random()<.4: lcheck(S[z],snaps[z],'snap'); k('COMMIT',S[z]); snaps[z]=None
        rb=R.random()<.25; old=dict(VAL); k('BEGIN')
        for _ in range(R.randint(1,4)):
            i=R.randint(1,44); m=R.random()
            if i in VAL:
                a,b,x=VAL[i]
                if m<.35: a=longv() if R.random()<.5 or a is None else ('Z'+a[1:]); st=f's = {q_(a)}'
                elif m<.6: b=longb(); st=f'b = {q_(b)}'
                elif m<.75: x+=1; st='n = n + 1'
                elif m<.85 and a is not None and len(a)<20000: a=a+'tail'; st="s = s || 'tail'"
                else:
                    if any(snaps) : continue
                    [k(f'DELETE FROM {t} WHERE id = {i}') for t in LT]; VAL.pop(i); continue
                VAL[i]=(a,b,x)
                for t in LT:
                    e=k(f'UPDATE {t} SET {st} WHERE id = {i}')[2]
                    if e: diff('update',t,st[:80],e)
            elif i not in old and not any(snaps):
                a,b=longv(),longb(); es=[k(f'INSERT INTO {t} VALUES ({i}, {q_(a)}, {q_(b)}, {i})')[2] for t in LT]
                if any(es): print('ins',es); rb=True; break
                VAL[i]=(a,b,i)
        lcheck(c,VAL,'own'); k('ROLLBACK' if rb else 'COMMIT')
        if rb: VAL=old
    lcheck(c,VAL,'after')
print('seed',seed,'checks',n,'diffs',bad,'dim',DIM); s.stop(); s.clean()
