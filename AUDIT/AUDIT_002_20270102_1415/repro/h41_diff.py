"""Differential of the KDS engine against SQLite over six physical twins of one logical table.
usage: h41_diff.py SEED SECONDS [ROWS] ; env KB=build|build-rel, MODES=...
Every executed statement is appended to <data>/../log-<seed>.sql (session-tagged)."""
import sys,random,sqlite3,re,struct,time,uuid,datetime,os
from decimal import Decimal
from h41_srv import *
seed=int(sys.argv[1]); SECS=int(sys.argv[2]); NROWS=int(sys.argv[3]) if len(sys.argv)>3 else 400
R=random.Random(seed)
DWOFF=10**26
EPOCH=datetime.datetime(1970,1,1)
# ------------------------------------------------------------------ kinds
TYPES={'i8':['int8'],'u64':['uint64'],'i16':['int16'],'i32':['int32'],'i64':['int64'],'dec':['decimal(10,2)'],'dcw':['decimal(25,3)'],'date':['date'],
 'ts':['timestamp'],'str':['varchar(16)','varchar(24)','varchar(64)'],'chr':['char(6)'],'bool':['bool'],'bya':['bytea(16)'],'flt':['float64'],'uid':['uuid']}
INTK=('i8','i16','i32','i64')
def fmtdec(v,s):
    n=v<0; d=str(abs(v)).rjust(s+1,'0'); return ('-' if n else '')+d[:-s]+'.'+d[-s:]
def lit(k,v):
    if v is None: return 'NULL'
    if k in INTK or k=='bool' or k=='cnt': return str(v)
    if k=='u64': return str(int(v))
    if k=='dec': return "'"+fmtdec(v,2)+"'"
    if k=='dcw': return "'"+fmtdec(int(v)-DWOFF,3)+"'"
    if k=='flt': return "'"+repr(v)+"'"
    if k=='ts': return "'"+(v[:-7] if v.endswith('.000000') else v)+"'"
    return "'"+v+"'"
def norm(k,s):
    if s is None: return None
    if k in INTK or k in('bool','cnt'): return int(s)
    if k=='u64': return str(int(s)).zfill(20)
    if k=='dec': return int(Decimal(s).scaleb(2))
    if k=='dcw': return str(int(Decimal(s).scaleb(3))+DWOFF).zfill(27)
    if k=='flt': return float(s)
    if k=='ts': return s if '.' in s else s+'.000000'
    return s
def par(k,v):
    T={'i8':(kwp.T_INT8,0),'u64':(kwp.T_UINT64,0),'i16':(kwp.T_INT16,0),'i32':(kwp.T_INT32,0),'i64':(kwp.T_INT64,0),'dec':(kwp.T_DECIMAL,(10<<8)|2),'dcw':(kwp.T_DECIMAL_WIDE,(25<<8)|3),'date':(kwp.T_DATE,0),'ts':(kwp.T_TIMESTAMP,0),
       'str':(kwp.T_VARCHAR,0),'chr':(kwp.T_CHAR,0),'bool':(kwp.T_BOOL,0),'bya':(kwp.T_BYTEA,0),'flt':(kwp.T_FLOAT,0),'uid':(kwp.T_UUID,0)}[k]
    if v is None: return T+(None,)
    if k in('i8','i16','i32') and not -2**(int(k[1:])-1)<=v<2**(int(k[1:])-1): return (kwp.T_INT64,0,struct.pack('<q',v))
    if k=='i8': b=struct.pack('<b',v)
    elif k=='u64': b=struct.pack('<Q',int(v))
    elif k=='i16': b=struct.pack('<h',v)
    elif k=='i32': b=struct.pack('<i',v)
    elif k=='i64': b=struct.pack('<q',v)
    elif k=='dec': b=struct.pack('<q',v)
    elif k=='dcw': b=(int(v)-DWOFF).to_bytes(16,'little',signed=True)
    elif k=='date': b=struct.pack('<i',(datetime.datetime.strptime(v,'%Y-%m-%d')-EPOCH).days)
    elif k=='ts': d=datetime.datetime.strptime(v,'%Y-%m-%d %H:%M:%S.%f')-EPOCH; b=struct.pack('<q',(d.days*86400+d.seconds)*10**6+d.microseconds)
    elif k=='bool': b=bytes([v])
    elif k=='bya': b=bytes.fromhex(v)
    elif k=='flt': b=struct.pack('<d',v)
    elif k=='uid': b=uuid.UUID(v).bytes
    else: b=v.encode()
    return T+(b,)
P32='p'*32
def spread(k):
    "a wide random value"
    if k=='i8': return R.randint(-128,127)
    if k=='u64': return str(R.choice([R.randint(0,2**64-1),R.randint(0,500),R.randint(2**63-3,2**63+3)])).zfill(20)
    if k=='i16': return R.randint(-32768,32767)
    if k=='i32': return R.choice([R.randint(-2**31,2**31-1),R.randint(-500,500)])
    if k=='i64': return R.choice([R.randint(-2**63,2**63-1),R.randint(-500,500)])
    if k=='dec': return R.randint(-10**10+1,10**10-1)
    if k=='dcw': return str(R.randint(-10**25+1,10**25-1)+DWOFF).zfill(27)
    if k=='date': return (EPOCH+datetime.timedelta(days=R.randint(-25000,60000))).strftime('%Y-%m-%d')
    if k=='ts': return (EPOCH+datetime.timedelta(days=R.randint(-300,20000),seconds=R.randint(0,86399),microseconds=R.choice([0,0,R.randint(0,999999)]))).strftime('%Y-%m-%d %H:%M:%S.%f')
    if k=='str': return ''.join(R.choice('abAB_% 09') for _ in range(R.choice([1,3,12,13,14,20,40])))
    if k=='chr': return ''.join(R.choice('abAB 0') for _ in range(R.randint(0,6)))
    if k=='bool': return R.randint(0,1)
    if k=='bya': return bytes(R.randint(0,255) for _ in range(R.choice([0,1,5,13,14,33,50]))).hex()
    if k=='flt': return R.choice([R.uniform(-5,5),R.uniform(-1e18,1e18),float(R.randint(-9,9))])
    if k=='uid': return str(uuid.UUID(int=R.getrandbits(128)))
BOUND={'i8':[-128,127,0,-1,1,5],'u64':[str(x).zfill(20) for x in(0,1,2**63-1,2**63,2**64-1,2**53,42)],'i16':[-32768,32767,0,-1,1],'i32':[-2**31,2**31-1,0,-1,1,2],'i64':[-2**63,2**63-1,0,-1,1,2**31,2**52],'dec':[0,1,-1,-10**10+1,10**10-1,100],
 'dcw':[str(x+DWOFF).zfill(27) for x in(0,1,-1,10**25-1,-10**25+1,2**64,-2**64,2**63)],
 'date':['1970-01-01','1969-12-31','2000-02-29','2026-12-31','1900-01-01','2999-12-31'],
 'ts':[x for x in('1970-01-01 00:00:00.000000','1969-12-31 23:59:59.999999','2026-10-01 00:00:00.000000','2026-10-01 23:59:59.999999','2026-10-02 00:00:00.000000','2026-10-01 12:00:00.000000')],
 'str':['','a','a ','A','ab','abc',P32,P32+'x',P32+'y',P32[:-1],P32+'x'*30,'z'*13,'z'*14,'q'*100,'%','a_c','L'*9000,'L'*9000+'x',' '],
 'chr':['','a','a ','ab','abcdef','ABCDEF',' '],'bool':[0,1],'bya':['','00','0000','ff','00ff','ab'*13,'ab'*14,'ab'*32,'ab'*32+'00','ab'*33],
 'flt':[0.0,0.1,-0.1,1.0,1e300,-1e300,5e-324,2.5],'uid':['00000000-0000-0000-0000-000000000000','ffffffff-ffff-ffff-ffff-ffffffffffff','123e4567-e89b-12d3-a456-426614174000']}
DOM={k:(R.sample(BOUND[k],min(len(BOUND[k]),7))+[spread(k) for _ in range(R.choice([2,5]))]) for k in TYPES}
def val(k,null=0.0):
    if null and R.random()<null: return None
    return R.choice(DOM[k]) if R.random()<.85 else spread(k)
# ------------------------------------------------------------------ schema
cols={}   # name->(kind,notnull)
for k in TYPES: cols['n_'+k]=(k,True); cols['q_'+k]=(k,False)
cols['n2_i32']=('i32',True); cols['n2_str']=('str',True)
decl={c:R.choice(TYPES[k]) for c,(k,_) in cols.items()}
order=list(cols); R.shuffle(order)
V=['a','b','c','d','e','f']; idx={v:{} for v in V}; cab={v:[] for v in V}
CONF='sort_max_rows = 60000\n'+('checkpoint_interval_ms = %d\n'%R.choice([200,1000,60000]) if os.environ.get('CRASH') else '')+'\n'.join(R.choice(x) for x in [['','join_order = planned'],['','','join_build_max_rows = 0','join_build_max_rows = 40'],['','','varheap_reuse = off'],['','','index_purge_driver = on'],['','cabin_max_entries_per_value = 5','cabin_max_values = 3'],['','','disk_queue = ring'],['','wal_update_delta = off']])
srv=Srv(f's{seed}',cores=int(os.environ.get('CORES','1')),port=27100+seed%90,extra=CONF)
LOG=open(f'{D}/log-{seed}.sql','w')
c=srv.c(); c2=None; intx=False
L=sqlite3.connect(':memory:',isolation_level=None)
def setup_sqlite(l):
    l.execute('PRAGMA case_sensitive_like=ON')
    l.create_function('KDATE',1,lambda x:None if x is None else x[:10],deterministic=True)
    class A:
        def __init__(s): s.t=0;s.n=0
        def step(s,x):
            if x is not None: s.t+=x; s.n+=1
        def finalize(s):
            if not s.n: return None
            q=abs(s.t)//s.n; r=abs(s.t)%s.n
            if 2*r>s.n or (2*r==s.n and q%2): q+=1
            return -q if s.t<0 else q
    l.create_aggregate('KAVG',1,A)
    class W(A):
        def step(s,x):
            if x is not None: s.t+=int(x)-DWOFF; s.n+=1
        def finalize(s): return None if not s.n else str(s.t+DWOFF).zfill(27)
    l.create_aggregate('KWSUM',1,W)
setup_sqlite(L)
def ddl(v,sql):
    for i in range(6):
        e=raw(sql)[2]
        if not e or v=='a' or 'CONFLICT' not in e.upper() and 'waited' not in e: break
        time.sleep(.3)
    if e: print('DDL',sql,e[:300])
    return e
def raw(sql,conn=None,tag='1'):
    LOG.write(f'{tag}|{sql}\n')
    try: rows,t,e=(conn or c).fetch(sql)
    except Exception as x:
        LOG.flush(); print('CONN LOST',repr(x),srv.p.poll(),sql[:400]); print(open(srv.d+'/out.txt').read()[-1500:]); finish(); os._exit(3)
    return rows,t,(str(e) if e else None)
def must(sql):
    r=raw(sql)
    if r[2]: print('SETUP REFUSED',sql[:500],r[2]); finish(); os._exit(2)
    return r
AFF={'flt':'REAL'}
def sqt(k): return 'INTEGER' if k in INTK or k in('bool','dec') else AFF.get(k,'TEXT')
L.execute('CREATE TABLE t (id INTEGER PRIMARY KEY, g INTEGER NOT NULL, u INTEGER NOT NULL UNIQUE, '+', '.join(f'{x} {sqt(cols[x][0])}' for x in order)+')')
body=', '.join(f"{x} {decl[x]}{' NOT NULL' if cols[x][1] else ' NULL'}" for x in order)
must(f'CREATE TABLE t_a (id int64 PRIMARY KEY, g int16 NOT NULL, u int64 NOT NULL, {body}) BTREE SPARE 4')
must(f'CREATE TABLE t_b (id int64 PRIMARY KEY, g int16 NOT NULL, u int64 NOT NULL, {body}) BTREE SPARE 4')
must(f'CREATE TABLE t_c (id int64 PRIMARY KEY, g int16 NOT NULL, u int64 NOT NULL, {body}) HEAP SPARE 4')
must(f'CREATE TABLE t_d (g int16 NOT NULL, id int64 NOT NULL, u int64 NOT NULL, {body}, PRIMARY KEY (g BITS 4, id BITS 30)) BTREE SPARE 4')
must(f'CREATE TABLE t_e (id int64 NOT NULL, g int16 NOT NULL, u int64 NOT NULL, {body}, PRIMARY KEY (n_str, id)) HEAP SPARE 4')
must(f'CREATE TABLE t_f (id int64 PRIMARY KEY, g int16 NOT NULL, u int64 NOT NULL, {body}) BTREE SPARE 4')
cols.update({'id':('i64',True),'g':('i16',True),'u':('i64',True)})
def nn(): return [x for x,(k,n) in cols.items() if n and x not in('id',)]
nidx=0
def mkindex(v,names=None,uniq=False,cov=None):
    global nidx
    nidx+=1; nm=f'ix{nidx}'
    if names is None:
        if uniq: names=R.choice([['u'],[R.choice(nn()),'id'],['u',R.choice(nn())],[R.choice(nn()),'u']])
        else:
            pool=nn(); names=R.sample(pool,R.choice([1,1,2,2,3,4]))
            if R.random()<.15 and 'id' not in names: names.append('id')
    names=list(dict.fromkeys(names))
    cov=cov if cov is not None else (R.sample([x for x in nn() if x not in names],R.choice([1,2,3])) if R.random()<.35 else [])
    sql=f"CREATE {'UNIQUE ' if uniq else ''}INDEX {nm} ON t_{v} ({', '.join(names)})"+(f" COVERING ({', '.join(cov)})" if cov else '')
    _,_,e=raw(sql)
    if e: note('ddl',sql,e); return None
    idx[v][nm]=(names,cov,uniq); return nm
REF={}
def note(cls,sql,e):
    k=cls+': '+re.sub(r"\d+","N",re.sub(r"'[^']*'","'_'",e))[:110]
    REF.setdefault(k,[0,sql])[0]+=1
def finish():
    print('conf',CONF.split())
    print(f'seed={seed} queries={NQ} dml={NDML} diffs={sum(x[0] for x in DIFF.values())} modes={dict(sorted(MODES.items()))} oracle_queries={STAT[0]} nonempty={STAT[1]} rows={STAT[2]}')
    for k,(n,ex) in DIFF.items(): print('  DIFFCLASS',k,n)
    for k,(n,ex) in sorted(REF.items(),key=lambda x:-x[1][0])[:int(os.environ.get('NREF','12'))]: print('  refused',n,k,'|',ex[:int(os.environ.get('WREF','200'))])
    LOG.close()
    srv.stop()
    if not DIFF: srv.clean()
    sys.stdout.flush()
NQ=NDML=0; DIFF={}; MODES={}
# ------------------------------------------------------------------ data
nextid=1; 
def newrow(i,g=None,ns=None):
    r={'id':i,'g':R.randint(0,7) if g is None else g,'u':R.randint(-2**40,2**40)}
    for x,(k,n) in cols.items():
        if x in r: continue
        r[x]=val(k,0 if n else .25)
    if ns is not None: r['n_str']=ns
    return r
def ins_sql(tab,rows,names,tail=''):
    return f"INSERT INTO {tab} ({', '.join(names)}) VALUES "+', '.join('('+', '.join(lit(cols[x][0],r[x]) for x in names)+')' for r in rows)+tail
def ins_lite(rows,names,tail=''):
    L.execute(f"INSERT INTO t ({', '.join(names)}) VALUES "+', '.join('('+','.join('?'*len(names))+')' for _ in rows)+tail,[r[x] for r in rows for x in names])
def begin():
    global intx
    iso=R.choice(['','',' ISOLATION LEVEL REPEATABLE READ',' ISOLATION LEVEL READ COMMITTED'])
    must('BEGIN'+iso); L.execute('BEGIN'); intx=True
def end(commit):
    global intx
    r=raw('COMMIT' if commit else 'ROLLBACK')
    if r[2]: L.execute('ROLLBACK'); note('txn','COMMIT',r[2]); raw('ROLLBACK')
    else: L.execute('COMMIT' if commit else 'ROLLBACK')
    intx=False
def dml(label,mk,lite):
    """runs mk(v) on every twin and lite() on the oracle; all or nothing"""
    global NDML,intx
    NDML+=1; own=not intx and R.random()<.5
    wrap=not intx
    L.execute('SAVEPOINT s')
    le=None; lr=None
    try: lr=lite()
    except sqlite3.Error as x: le=str(x)
    if le:
        L.execute('ROLLBACK TO s'); L.execute('RELEASE s'); note('lite-'+label,mk('a')[0][:200],le); return False
    started=False
    if wrap and not own: must('BEGIN'); started=True
    n=0
    for v in V:
        for sql in mk(v):
            rows,tag,e=raw(sql)
            if e:
                note('dml-'+label,sql[:300],e)
                if intx or started:
                    raw('ROLLBACK'); L.execute('ROLLBACK TO s'); L.execute('RELEASE s')
                    if intx: L.execute('ROLLBACK'); intx=False
                    return False
                if n==0: L.execute('ROLLBACK TO s'); L.execute('RELEASE s'); return False
                print('DIVERGED',label,v,e,sql[:600]); DIFF.setdefault('diverged-'+label,[0,sql])[0]+=1; finish(); os._exit(1)
            n+=1
            if lr is not None and ' RETURNING ' in sql:
                ks=lr[0]; got=sorted([tuple(norm(k,x) for k,x in zip(ks,r)) for r in rows],key=repr); want=sorted([tuple(r) for r in lr[1]],key=repr)
                if got!=want: report('returning-'+label,v,sql,want,got)
    if started: must('COMMIT')
    L.execute('RELEASE s'); return True
def report(cls,v,sql,want,got,extra=''):
    d=DIFF.setdefault(cls+'@'+v,[0,sql]); d[0]+=1
    if d[0]<=int(os.environ.get('MAXD','2')):
        sw,sg=set(map(repr,want)),set(map(repr,got))
        print(f'DIFF {cls} t_{v} intx={intx} want={len(want)} got={len(got)} missing={[x[:200] for x in list(sw-sg)[:3]]} extra={[x[:200] for x in list(sg-sw)[:3]]} {extra}\n   SQL {sql[:1500]}\n   idx={idx.get(v)}')
        LOG.write(f'#DIFF {cls} {v} {sql}\n'); LOG.flush(); sys.stdout.flush()
# ------------------------------------------------------------------ query generator
SL='\x01'
class G:
    def __init__(s): s.slots=[]
    def slot(s,k,like=False,col=None,op='='):
        s.slots.append((k,like,col or (k if k in('id','g') else None),op)); return f'{SL}{len(s.slots)-1}{SL}'
def pick(kinds=None,only=None): 
    p=[x for x,(k,n) in cols.items() if (kinds is None or k in kinds)]; return R.choice(p)
def RNG(g,k,x): return g.slot(k,False,x,'lo')+' AND '+g.slot(k,False,x,'hi')
OPR={'=':'=','<':'hi','<=':'hi','>':'lo','>=':'lo','!=':'x'}
def cmp_(g,q,k,x,ops):
    o=R.choice(ops); return f'{q} {o} {g.slot(k,False,x,OPR[o])}'
def expr_atom(g,al):
    m=R.randint(0,7)
    if m==0: return f"LENGTH({al}.{pick(('str',))}) {R.choice(['=','<','>'])} {R.choice([0,1,2,13,31,32,40])}"
    if m==1: return f"{R.choice(['UPPER','LOWER'])}({al}.{pick(('str',))}) = {g.slot('str')}"
    if m==2: d=R.randint(2,9); return f"{al}.id % {d} = {R.randrange(d)}"
    if m==3: return f"{al}.id + {R.randint(1,5)} {R.choice(['=','<','>'])} {g.slot('id')}"
    if m==4: x=pick(('str',)); return f"COALESCE({al}.{x}, 'zz') {R.choice(['=','<','>='])} {g.slot('str',False,x)}"
    if m==5: return f"CASE WHEN {al}.g < {R.randint(1,6)} THEN {al}.n_i32 ELSE {al}.n2_i32 END {R.choice(['=','<','>='])} {g.slot('i32',False,'n_i32')}"
    if m==6: x=pick(('str',)); return f"SUBSTRING({al}.{x}, {R.randint(1,3)}, {R.randint(0,4)}) = {R.choice(['{Q}','{Q}a{Q}','{Q}pp{Q}','{Q}b{Q}'])}".replace('{Q}'*2,"''").replace('{Q}',"'") if False else f"SUBSTRING({al}.{x}, {R.randint(1,3)}, {R.randint(1,4)}) = {g.slot('str')}"
    return f"({al}.q_bool IS NULL) = ({al}.g > {R.randint(0,6)})" if 'q_bool' in cols else f'{al}.id > 0'
def atom(g,al,hint=None):
    if hint is None and EXPR and R.random()<.06: return expr_atom(g,al)
    x=hint or pick(); k=cols[x][0]; r=R.random(); q=f'{al}.{x}'
    if not cols[x][1] and r<.12: return f"{q} IS {R.choice(['','NOT '])}NULL"
    if k=='str' and r<.2: return f"{q} {R.choice(['','NOT '])}LIKE {g.slot('str',True,x)}"
    if k=='ts' and r<.25: o=R.choice(['=','=','<','>=']); return f"DATE({q}) {o} {g.slot('date',False,x,OPR[o])}"
    if r<.30:
        y=pick((k,) if k not in INTK or R.random()<.8 else INTK)
        if y!=x: return f"{q} {R.choice(['=','<','>','<=','>=','!='])} {al}.{y}"
    if r<.55: return f"{q} = {g.slot(k,False,x)}"
    if r<.68: o=R.choice(['IN','IN','IN','NOT IN']); return f"{q} {o} ({', '.join(g.slot(k,False,x if o=='IN' else None) for _ in range(R.choice([1,2,3,6])))})"
    if r<.8: return f"{q} {R.choice(['','','','NOT '])}BETWEEN {RNG(g,k,x)}"
    return cmp_(g,q,k,x,['<','>','<=','>=','!='])
EXPR=True
def prefix(g,al,ix):
    "an index-shaped conjunction"
    names,cov,_=ix; p=R.randint(0,len(names)); out=[]; lst=False
    for x in names[:p]:
        k=cols[x][0]
        if not lst and R.random()<.25: out.append(f"{al}.{x} IN ({', '.join(g.slot(k,False,x) for _ in range(R.randint(2,4)))})"); lst=True
        else: out.append(f'{al}.{x} = {g.slot(k,False,x)}')
    if p<len(names) and (not out or R.random()<.7):
        x=names[p]; k=cols[x][0]; m=R.random(); q=f'{al}.{x}'
        if m<.4: out.append(f'{q} BETWEEN {RNG(g,k,x)}')
        elif m<.7: out.append(cmp_(g,q,k,x,['>','>='])); out.append(cmp_(g,q,k,x,['<','<=']))
        else: out.append(cmp_(g,q,k,x,['<','>','<=','>=']))
    rest=[x for x in names[p+1:]+cov]
    if rest and R.random()<.5: out.append(atom(g,al,R.choice(rest)))
    if R.random()<.3: R.shuffle(out)
    return ' AND '.join(out)
def anyix(v=None):
    a=[i for w in ([v] if v else V) for i in idx.get(w,{}).values()]
    return R.choice(a) if a else None
def pred(g,al,d=2,v=None):
    r=R.random(); ix=anyix(v)
    if ix and r<.3: return prefix(g,al,ix)
    if r<.36:
        I=lambda o='=':g.slot('id',False,'id',o); Gs=lambda o='=':g.slot('g',False,'g',o); m=R.randint(0,8)
        if m==0: return f"{al}.id = {I()}"
        if m==1: return f"{al}.id BETWEEN {I('lo')} AND {I('hi')}"
        if m==2: return f"{al}.id IN ({I()}, {I()}, {I()})"
        if m==3: return f"{al}.id > {I('lo')}"
        if m==4: return f"{al}.g = {Gs()} AND {al}.id >= {I('lo')}"
        if m==5: return f"{al}.g = {Gs()} AND {al}.id = {I()}"
        if m==6: return f"{al}.g IN ({Gs()}, {Gs()}) AND {al}.id BETWEEN {I('lo')} AND {I('hi')}"
        if m==7: return f"{al}.g BETWEEN {Gs('lo')} AND {Gs('hi')}"
        return f"{al}.id < {I('hi')}"
    if ix and r<.48: # union shaped
        return '('+' OR '.join('('+(prefix(g,al,anyix(v)) if R.random()<.75 else f"{al}.id {R.choice(['= '+g.slot('id'),'IN ('+g.slot('id')+', '+g.slot('id')+')','BETWEEN '+g.slot('id')+' AND '+g.slot('id')])}")+')' for _ in range(R.randint(2,4)))+')'
    if d>0 and r<.6:
        o=R.choice([' AND ',' AND ',' OR ']); return '('+o.join(pred(g,al,d-1,v) for _ in range(R.randint(2,3)))+')'
    if d>0 and r<.65: return f'NOT ({pred(g,al,d-1,v)})'
    return atom(g,al)
def subq(g,al,d):
    b='s%d'%R.randint(0,999); x=pick(); k=cols[x][0]; fam=INTK if k in INTK and R.random()<.2 else (k,); y=pick(fam); T=f'@{R.randint(0,9)}@'
    w=pred(g,b,1); corr=''
    if R.random()<.6:
        z=pick(); kz=cols[z][0]; corr=f" AND {b}.{pick(INTK if kz in INTK and R.random()<.2 else (kz,))} {R.choice(['=','=','=','<'])} {al}.{z}"
    m=R.random()
    if m<.35: return f"{al}.{x} {R.choice(['','NOT '])}IN (SELECT {b}.{y} FROM {T} AS {b} WHERE {w}{corr})"
    if m<.8: return f"{R.choice(['','NOT '])}EXISTS (SELECT {b}.id FROM {T} AS {b} WHERE {w}{corr})"
    return f"{al}.{x} {R.choice(['=','<','>='])} (SELECT {R.choice(['MIN','MAX'])}({b}.{y}) FROM {T} AS {b} WHERE {w}{corr})"
def anchor():
    r=L.execute('SELECT * FROM t WHERE id>=? ORDER BY id LIMIT 1',(R.randint(1,max(nextid,2)),)); n=[d[0] for d in r.description]; r=r.fetchone(); return dict(zip(n,r)) if r else None
def idval():
    return R.choice([R.randint(1,max(nextid,2)),R.randint(1,max(nextid,2)),R.randint(1,max(nextid,2)),0 if R.random()<.1 else 1,nextid+5])
def slotval(s,null=.02,anc=None):
    k,like,col,op=s if len(s)==4 else (s[0],s[1],None,'=')
    if anc and col in anc and anc[col] is not None and op!='x' and R.random()<.8:
        a=anc[col]
        if like: b=a[:R.randint(0,min(len(a),34))]; return R.choice([b+'%','%'+b+'%',a if len(a)<40 else b+'%',(b[:-1]+'_%') if b else '%'])
        if k=='date' and len(a)>10: a=a[:10]
        if op=='=': return a
        for _ in range(3):
            d=slotval((k,False,None,'='),0)
            if d is not None and ((op=='lo' and d<=a) or (op=='hi' and d>=a)): return d
        return a
    if isinstance(k,tuple): return k[2]
    if k=='id': return idval()
    if k=='g': return R.randint(0,8)
    if R.random()<null: return None
    if like:
        b=val('str') or ''; b=b[:R.randint(0,len(b))] if len(b)<40 else b[:R.randint(28,34)]; return R.choice([b+'%',b+'%','%'+b,b+'_','%'+b+'%',b])
    if k=='i8' and R.random()<.04: return R.choice([128,-129,300,2**31,-2**63])
    if k in('i16','i32') and R.random()<.04: return R.choice([32768,-32769,40000,2**31,-2**31-1,2**40,2**63-1,-2**63] if k=='i16' else [2**31,-2**31-1,2**40,2**63-1,-2**63])
    return val(k)
def kk0(k): return k[1] if isinstance(k,tuple) else k
def kk(k): return k[1] if isinstance(k,tuple) else 'i64' if k=='id' else 'i16' if k=='g' else k
class Q: pass
def mkquery(v):
    q=Q(); g=G(); r=R.random(); q.kinds=None; q.exact=False; q.jorder=None; q.jlimit=None; q.order=None; q.limit=None; q.layer=False; q.single=False
    def proj(al,n): 
        xs=[R.choice(list(cols)) for _ in range(n)]; return [(f'{al}.{x}',cols[x][0]) for x in xs]
    if r<.55:   # single relation
        al='T@' if R.random()<.0 else 'a'; q.single=True
        w=pred(g,'a',2,v) if R.random()<.93 else ''
        if R.random()<.15: w+=(' AND ' if w else '')+atom(g,'a')
        if R.random()<.08: w+=(' AND ' if w else '')+subq(g,'a',1); q.single=False
        frm='@0@ AS a'; m=R.random()
        if m<.55:
            it=[('a.id','i64')]+proj('a',R.choice([1,2,4])); 
            if R.random()<.5:
                ob=[]; ix=anyix(v)
                if ix and R.random()<.65:
                    n=ix[0]; s=R.randint(0,len(n)-1); ob=[x for x in n[s:]]; 
                    if R.random()<.3: ob=ob[:R.randint(1,len(ob))]
                    de=R.random()<.5; ob=[(x,de) for x in ob]
                    if R.random()<.4 and 'id' not in [x for x,_ in ob]: ob.append(('id',de))
                elif R.random()<.4: ob=[(x,R.random()<.5) for x in R.choice([['id'],['g','id'],['id'],['n_str','id']])]
                else: ob=[(x,R.random()<.5) for x in R.sample(list(cols),R.randint(1,3))]
                q.order=ob
                if R.random()<.75: q.limit=(R.choice([0,1,2,5,20,100]),R.choice([0,0,0,1,7,50]))
            elif R.random()<.25: q.limit=(R.choice([1,5,30]),0)
            tail=''
        elif m<.72:  # global aggregates
            it=[('COUNT(*)','cnt')]
            for _ in range(R.randint(0,3)):
                x=pick(); k=cols[x][0]; f=R.choice(['COUNT','MIN','MAX','SUM','CD'])
                if f=='SUM':
                    if k in('i8','i16','i32','dec'): it.append((f'SUM(a.{x})',k if k=='dec' else 'i64'))
                    elif k=='dcw': it.append((f'SUM(a.{x})',k))
                elif f=='COUNT': it.append((f'COUNT(a.{x})','cnt'))
                elif f=='CD': it.append((f'COUNT(DISTINCT a.{x})','cnt'))
                elif k not in('bool',): it.append((f'{f}(a.{x})',k))
            tail=''
        elif m<.9:
            gs=R.sample([x for x in cols if x not in('id','u')],R.randint(1,2)); it=[(f'a.{x}',cols[x][0]) for x in gs]+[('COUNT(*)','cnt')]
            x=pick(); 
            if cols[x][0]!='bool': it.append((f'{R.choice(["MIN","MAX"])}(a.{x})',cols[x][0]))
            tail=' GROUP BY '+', '.join('a.'+x for x in gs)
            if R.random()<.35: tail+=f" HAVING COUNT(*) {R.choice(['>','<','='])} {R.randint(1,5)}"
            if all(cols[x][1] for x in gs) and R.random()<.5: tail+=f" ORDER BY {R.choice(['COUNT(*) DESC, ','COUNT(*), ',''])}"+', '.join('a.'+x+R.choice(['',' DESC']) for x in gs)+f' LIMIT {R.choice([1,3,10,100])}'+R.choice(['',' OFFSET 2']); q.exact=True
        else:
            xs=R.sample([x for x in cols if x not in('id','u')],R.randint(1,3)); it=[('DISTINCT a.'+xs[0],cols[xs[0]][0])]+[(f'a.{x}',cols[x][0]) for x in xs[1:]]; tail=''
        if R.random()<.06 and m<.55 and not q.order:  # expression in the select list: query layer
            x=pick(('i32',)); it.append((f'COALESCE(a.{x}, 7)','i32')); 
        q.items=it; q.body=f' FROM {frm}'+(f' WHERE {w}' if w else '')+tail
    elif r<.8:  # join
        n=R.choice([2,2,2,3]); al=['a','b','c'][:n]; frm='@0@ AS a'; lj=R.random()<.25
        if lj: n=2; al=al[:2]
        w=[f'a.id BETWEEN {g.slot("id")} AND {g.slot("id")}' if R.random()<.5 else pred(g,'a',1,v)]
        for i in range(1,n):
            x=pick(); k=cols[x][0]; y=pick(INTK if k in INTK and R.random()<.3 else (k,)) if R.random()<.7 else x; o=al[R.randrange(i)]
            frm+=f" {R.choice(['LEFT JOIN','LEFT JOIN','RIGHT JOIN','FULL JOIN']) if lj and R.random()<.6 else 'JOIN'} @{i}@ AS {al[i]} ON {al[i]}.{y} = {o}.{x}"
            if lj or n==3 or R.random()<.3 : frm+=f" AND {al[i]}.g = {o}.g"
        for z in al[1:]:
            if R.random()<.6: w.append(pred(g,z,1,v))
        if R.random()<.2: w.append(f"{al[1]}.{'n_i32'} {R.choice(['<','>=','!='])} a.{R.choice(['n2_i32','q_i32','g'])}")
        if R.random()<.15: w.append(subq(g,R.choice(al),1))
        if R.random()<.5: q.items=[(f'{z}.id','i64') for z in al]+proj(R.choice(al),1); tail=''
        elif R.random()<.5: q.items=[('COUNT(*)','cnt'),('MIN(a.n_str)','str'),(f'MAX({al[-1]}.n_dec)','dec')]; tail=''
        else: q.items=[('a.g','i16'),('COUNT(*)','cnt')]; tail=' GROUP BY a.g'
        if tail=='' and q.items[0][1]=='i64' and R.random()<.2: q.limit=(R.choice([1,5,30]),0)
        if R.random()<.5 and tail=='' and not q.limit and q.items[0][1]=='i64':
            obs=[f'{z}.{x}' for z,x in {(R.choice(al),R.choice(list(cols))) for _ in range(R.randint(0,2))}]
            obs=[(e,R.random()<.5) for e in dict.fromkeys(obs+[f'{z}.id' for z in (al if R.random()<.6 else al[::-1])])]
            q.jorder=obs; q.exact=True; q.limit=None; q.jlimit=(R.choice([1,3,20,1000]),R.choice([0,0,2])) if R.random()<.7 else None
        q.body=f' FROM {frm} WHERE '+' AND '.join(w)+tail
    elif r<.9: # subquery heavy
        q.items=[('a.id','i64')]+proj('a',1); w=[subq(g,'a',1)]
        if R.random()<.7: w.append(pred(g,'a',1,v))
        R.shuffle(w); s=' AND '.join(w) if R.random()<.8 else '('+' OR '.join(w)+')'
        q.body=f' FROM @0@ AS a WHERE {s}'
    elif r<.96: # set operations
        x,y=pick(),pick(); ks=[cols[x][0],cols[y][0]]; x2,y2=pick((ks[0],)),pick((ks[1],)); op=R.choice(['UNION','UNION ALL','INTERSECT','EXCEPT'])
        q.items=[(f'a.{x}',ks[0]),(f'a.{y}',ks[1])]
        q.body=f" FROM @0@ AS a WHERE {pred(g,'a',1,v)} {op} SELECT b.{x2}, b.{y2} FROM @1@ AS b WHERE {pred(g,'b',1,v)}"
    else: # derived
        xs=R.sample([z for z in cols if z!='id'],2); w=pred(g,'a',1,v)
        inner=f"SELECT a.id, a.{xs[0]} AS x, a.{xs[1]} AS y FROM @0@ AS a WHERE {w}"
        q.items=[('d.id','i64'),('d.x',cols[xs[0]][0]),('d.y',cols[xs[1]][0])]; q.body=f' FROM ({inner}) AS d WHERE d.id > {g.slot("id")}'
    q.slots=g.slots; return q
def okey(ob): return ', '.join(f"a.{x}{' DESC' if d else ''}" for x,d in ob)
def render(q,vals,tabs,mode='text',plan='',names=None):
    s='SELECT '+', '.join(e for e,_ in q.items)+q.body
    if q.order: s+=' ORDER BY '+okey(q.order)
    if q.limit: s+=f' LIMIT {q.limit[0]}'+(f' OFFSET {q.limit[1]}' if q.limit[1] else '')
    if q.jorder: s+=' ORDER BY '+', '.join(e+(' DESC' if d else '') for e,d in q.jorder)+(f' LIMIT {q.jlimit[0]}'+(f' OFFSET {q.jlimit[1]}' if q.jlimit[1] else '') if q.jlimit else '')
    s+=plan
    s=re.sub(r'@(\d)@',lambda m:tabs[int(m[1])%len(tabs)],s)
    if mode=='text': return re.sub(SL+r'(\d+)'+SL,lambda m:lit(kk(q.slots[int(m[1])][0]),vals[int(m[1])]),s)
    if mode=='call': return re.sub(SL+r'(\d+)'+SL,lambda m:'$p'+m[1],s)
    od=[int(x) for x in re.findall(SL+r'(\d+)'+SL,s)]
    return re.sub(SL+r'(\d+)'+SL,'?',s),[par(kk(q.slots[i][0]),vals[i]) for i in od]
def lite(l,q,vals,lim=True):
    it=[]
    for e,k in q.items:
        if k=='dcw' and e.startswith('SUM('): e='KW'+e
        it.append(e)
    s='SELECT '+', '.join(it)+(', '+', '.join('a.'+x for x,_ in q.order) if q.order else '')+q.body
    s=s.replace('DATE(','KDATE(').replace('SUBSTRING(','substr(')
    s=re.sub(r'@\d@','t',s); s=re.sub(SL+r'(\d+)'+SL,lambda m:':p'+m[1],s)
    if q.order: s+=' ORDER BY '+', '.join(f"a.{x}{' DESC NULLS FIRST' if d else ' NULLS LAST'}" for x,d in q.order)
    if q.jorder: s+=' ORDER BY '+', '.join(e+(' DESC NULLS FIRST' if d else ' NULLS LAST') for e,d in q.jorder)+(f' LIMIT {q.jlimit[0]} OFFSET {q.jlimit[1]}' if q.jlimit else '')
    cur=l.execute(s,{f'p{i}':x for i,x in enumerate(vals)}); rows=cur.fetchmany(30001)
    return rows
def bad(q,want,got):
    "want = oracle rows (with order keys appended when ordered, no LIMIT); got = normalised rows"
    n=len(q.items)
    if q.exact: return [repr(tuple(r)) for r in want]!=[repr(x) for x in got]
    if not q.order:
        if q.limit:
            w=[repr(tuple(r)) for r in want]; exp=min(q.limit[0],max(0,len(w)-q.limit[1]))
            if len(got)!=exp: return True
            ws=set(w); return any(repr(x) not in ws for x in got)
        return sorted(map(repr,map(tuple,want)))!=sorted(map(repr,got))
    byid={r[0]:(repr(tuple(r[:n])),tuple(r[n:])) for r in want}
    lo,hi=(q.limit[1],q.limit[1]+q.limit[0]) if q.limit else (0,len(want))
    ek=[repr(tuple(r[n:])) for r in want[lo:hi]]
    if len(ek)!=len(got) or len({x[0] for x in got})!=len(got): return True
    for x,e in zip(got,ek):
        if x[0] not in byid or byid[x[0]][0]!=repr(x) or repr(byid[x[0]][1])!=e: return True
    return False
def closest(conn,nm):
    conn.sock.sendall(kwp.frame(kwp.C_CLOSE,kwp._Writer().u8(1).s(nm).take())+kwp.frame(kwp.C_SYNC))
    while conn._recv_frame()[0]!=kwp.S_READY: pass
STAT=[0,0,0]
def chunk(conn,nm,sql,ps,n):
    "one portal fetched n rows at a time"
    k=kwp; W=k._Writer; b=W().s('ch').s(nm or '').u16(len(ps))
    for o,m,v in ps:
        b.u32(o).u32(m)
        b.u32(0xFFFFFFFF) if v is None else b.u32(len(v)).raw(v)
    conn.sock.sendall((b'' if nm else k.frame(k.C_PARSE,W().s('').text(sql).take()))+k.frame(k.C_BIND,b.take())+k.frame(k.C_EXECUTE,W().s('ch').u32(n).take()))
    f=[]; rows=[]; err=None
    while True:
        t,_,p=conn._recv_frame()
        if t==k.S_ROW_DESC: f=conn._row_desc(p)
        elif t==k.S_ROW_BATCH: rows+=conn._row_batch(p,len(f))
        elif t==k.S_PORTAL_SUSPENDED: conn._send(k.C_CONTINUE,W().s('ch').u32(n).take())
        elif t==k.S_COMPLETE: break
        elif t==k.S_ERROR: err=conn._error(p); break
    conn.sock.sendall(k.frame(k.C_CLOSE,W().u8(2).s('ch').take())+k.frame(k.C_SYNC))
    while conn._recv_frame()[0]!=k.S_READY: pass
    if err: raise err
    MODES['chunk']=MODES.get('chunk',0)+1
    return f,rows,'',0
prep={}; npre=0; tmpl=[]; ntm=0
def planclause(v,q):
    ch=['SCAN','TUPLE_KEY']
    for n in idx[v]: ch+= [f'INDEX {n}',f'INDEX {n} (PROBE)',f'INDEX {n} (RANGE)',f'INDEX {n} (ORDERED)',f'INDEX {n} (SKIP)',f'INDEX {n} (SKIP)',f'INDEX {n} (SKIP) CAP {R.choice([1,3,10,1000])}',f'INDEX {n} CAP {R.choice([1,2,5,50])}']
    return f' PLAN (ACCESS a {R.choice(ch)})'
def check(q,v,l,conn,tag,reps):
    global NQ,npre,ntm
    for rep in range(reps):
        anc=anchor() if R.random()<.75 else None
        vals=[slotval(s,anc=anc) for s in q.slots] if rep==0 or R.random()<.5 else vals
        try: want=lite(l,q,vals)
        except sqlite3.Error as x: note('lite-query',q.body[:150],str(x)); return
        if len(want)>30000: return
        STAT[0]+=1; STAT[1]+=bool(want); STAT[2]+=len(want)
        ks=[k for _,k in q.items]
        vs=[v]+[w for w in R.sample(V,2) if w!=v]
        if rep and R.random()<.7: vs=[v]
        for w in vs:
            tabs=['t_'+w]+['t_'+R.choice(V) for _ in range(9)]
            modes=['text']
            if R.random()<.35: modes.append('prep')
            if q.single and R.random()<.3 and not q.body.count('HAVING'): modes.append('plan')
            if tag=='1' and not intx and R.random()<.03 and len(q.slots)<=16: modes.append('call')
            if R.random()<.03: modes.append('way')
            if intx and tag=='1' and q.single and not q.order and not q.limit and R.random()<.2 and 'COUNT' not in q.body and 'GROUP' not in q.body and 'COUNT' not in q.items[0][0] and 'DISTINCT' not in q.items[0][0]: modes.append('lock')
            for m in modes:
                NQ+=1; MODES[m]=MODES.get(m,0)+1; par_=''
                if m=='way':
                    if intx or tag!='1': continue
                    sql='WAYSTONE ON '+render(q,vals,tabs); r=raw(sql)
                    if r[2]: note('way',sql,r[2]); continue
                    sql=render(q,vals,tabs); raw(sql); rows,_,e=raw(sql)
                elif m in('text','plan','lock'):
                    sql=render(q,vals,tabs,plan=planclause(w,q) if m=='plan' else ' FOR UPDATE' if m=='lock' else ''); rows,_,e=raw(sql,conn,tag)
                elif m=='call':
                    ntm+=1; nm=f'tm{ntm}'; sql=f"CREATE TEMPLATE {nm} ("+', '.join(f"p{i} {dict(id='int64',g='int16',str='varchar',chr='char(6)').get(k) or TYPES[k][0]}" for i,(k,_) in enumerate((kk0(z[0]),0) for z in q.slots))+') AS '+render(q,vals,tabs,'call')+'; END'
                    r=raw(sql)
                    if r[2]: note('template',sql,r[2]); continue
                    tmpl.append(nm); sql=f"CALL {nm}("+', '.join(lit(kk(s[0]),x).strip("'" if kk(s[0]) in('dec','dcw') else '') for s,x in zip(q.slots,vals))+')'; rows,_,e=raw(sql)
                    par_=render(q,vals,tabs,'call')
                else:
                    sql,ps=render(q,vals,tabs,'prep')
                    key=(tag,sql)
                    nm=prep.get(key) if R.random()<.8 else ''
                    try:
                        if nm is None:
                            npre+=1
                            if sum(k[0]==tag for k in prep)>=60:
                                kz=R.choice([k for k in prep if k[0]==tag]); closest(conn,prep.pop(kz))
                            nm=f'q{npre}'; conn.prepare(nm,sql); prep[key]=nm
                        LOG.write(f'{tag}|--prep {nm} {render(q,vals,tabs)}\n')
                        f,rr,_,_=(conn.execute(sql,ps,statement=nm or None) if R.random()<.7 or len(want)>400 else chunk(conn,nm,sql,ps,R.choice([1,7,100]))); fn=[kwp.renderer_for(z) for z in f]
                        rows=[[None if z is None else h(z) for h,z in zip(fn,y)] for y in rr]; e=None
                    except kwp.KwpError as x: e=str(x)
                    par_=repr(vals)[:300]
                if e:
                    note(m,sql,e)
                    if 'CORRUPT' in e.upper() or 'INTERNAL' in e.upper(): report('error-'+m,w,sql,[],[],e[:300])
                    if intx and raw('SELECT a.id FROM t_a AS a WHERE a.id = 1')[2]: raw('ROLLBACK'); L.execute('ROLLBACK'); globals()['intx']=False; return
                    continue
                try: got=[tuple(norm(k,x) for k,x in zip(ks,r)) for r in rows]
                except Exception as x: report('badvalue-'+m,w,sql,want,[],repr(x)+str(rows[:2])); continue
                if bad(q,want,got):
                    n=len(q.items); ww=[tuple(r[:n]) for r in want]
                    again=raw(render(q,vals,tabs),conn,tag); a2='' if again[2] else f'text-again={len(again[0])}'
                    report(('snap-' if tag=='2' else '')+m,w,sql,ww,got,f'{a2} order={q.order} limit={q.limit} {par_}')
# ------------------------------------------------------------------ changes
def bare(s,v): return s.replace('T@.',f't_{v}.' if v else 't.')
def dpred():
    global EXPR
    g=G(); EXPR=False; w=pred(g,'T@',1); EXPR=True; anc=anchor() if R.random()<.7 else None; vals=[slotval(s,0,anc) for s in g.slots]
    def k(v): return bare(re.sub(SL+r'(\d+)'+SL,lambda m:lit(kk(g.slots[int(m[1])][0]),vals[int(m[1])]),w),v)
    lw=bare(re.sub(SL+r'(\d+)'+SL,lambda m:':p'+m[1],w).replace('DATE(','KDATE('),None)
    return k,lw,{f'p{i}':x for i,x in enumerate(vals)}
def setitem():
    x=R.choice([z for z in cols if z not in('id','g','u')]); k,n=cols[x]; r=R.random()
    if r<.5: v=val(k,0 if n else .2); return x,lit(k,v),(lambda p,v=v:(':'+p,v))
    if r<.7:
        y=R.choice([z for z,(kz,nz) in cols.items() if kz==k and (nz or not n) and decl.get(z,'').split('(')[0]==decl.get(x,'').split('(')[0]]); return x,y,(lambda p:(y,None))
    if k in('i16','i32','i64','dec'):
        d=R.randint(1,9); ls=lit(k,d*100 if k=='dec' else d); lo=lit(k,-10**4); hi=lit(k,10**4)
        e=lambda a,b,c_:f'CASE WHEN {x} > {a} AND {x} < {b} THEN {x} + {c_} ELSE {x} END'
        f=lambda a:a.strip("'")
        return x,e(f(lo),f(hi),f(ls)),(lambda p:(e(-10**4,10**4,d*100 if k=='dec' else d),None))
    if k=='str': e=f"CASE WHEN {x} = '' THEN 'e' ELSE UPPER({x}) END"; return x,e,(lambda p:(e,None))
    v=val(k); return x,lit(k,v),(lambda p,v=v:(':'+p,v))
def step_dml():
    global nextid
    r=R.random(); n=L.execute('SELECT COUNT(*) FROM t').fetchone()[0]
    names=[x for x in cols]
    if r<.25 or n<NROWS*.6:
        m=R.choice([1,1,3,20,60]); dead=[] if intx or snap else [i for i in (R.randint(1,nextid) for _ in range(m)) if not L.execute('SELECT 1 FROM t WHERE id=?',(i,)).fetchone()]
        ids=list(dict.fromkeys(dead+list(range(nextid,nextid+m-len(dead))))); nextid=max(nextid,max(ids)+1); R.shuffle(ids)
        rows=[newrow(i) for i in ids]; nm=names[:]; 
        if R.random()<.2: nm=[x for x in nm if cols[x][1] or R.random()<.5]
        dml('insert',lambda v:[ins_sql('t_'+v,rows,nm)],lambda:ins_lite(rows,nm))
    elif r<.33: # on conflict
        ex=L.execute('SELECT id,g,n_str FROM t ORDER BY RANDOM() LIMIT ?',(R.randint(1,5),)).fetchall() if False else [L.execute('SELECT id,g,n_str FROM t WHERE id>=? ORDER BY id LIMIT 1',(R.randint(1,nextid),)).fetchone() for _ in range(R.randint(1,5))]
        ex={e[0]:e for e in ex if e}; rows=[newrow(*e) for e in ex.values()]
        for _ in range(R.randint(0,3)): rows.append(newrow(nextid)); nextid+=1
        R.shuffle(rows)
        if R.random()<.4: tk=tl=' ON CONFLICT{} DO NOTHING'
        else:
            xs=R.sample([z for z in cols if z not in('id','g','u','n_str') and cols[z][0]!='bool'],R.randint(1,4)); tk=' ON CONFLICT{} DO UPDATE SET '+', '.join(f'{x} = EXCLUDED.{x}' for x in xs); tl=tk
        dml('conflict',lambda v:[ins_sql('t_'+v,rows,names,tk.format(' (n_str, id)' if v=='e' else R.choice(['',' (g, id)']) if v=='d' else ' (id)'))],lambda:ins_lite(rows,names,tl.format('(id)')))
    elif r<.68: # update
        kp,lp,pv=dpred()
        try: cnt=L.execute('SELECT COUNT(*) FROM t WHERE '+lp,pv).fetchone()[0]
        except sqlite3.Error: return
        if cnt>n*.5 and R.random()<.8: return
        its={}; 
        for _ in range(R.randint(1,4)): x,a,b=setitem(); its[x]=(a,b)
        sets=', '.join(f'{x} = {a}' for x,(a,b) in its.items()); pv=dict(pv); ls=[]
        for i,(x,(a,b)) in enumerate(its.items()):
            e,val_=b(f's{i}'); ls.append(f'{x} = {e}'); pv[f's{i}']=val_
        ret=R.random()<.25; rx=['id']+R.sample(names,2); rs=' RETURNING '+', '.join(rx) if ret else ''
        def lt():
            cur=L.execute(f"UPDATE t SET {', '.join(ls)} WHERE {lp}{rs}",pv); return ([cols[x][0] for x in rx],cur.fetchall()) if ret else None
        dml('update',lambda v:[f'UPDATE t_{v} SET {sets} WHERE {kp(v)}{rs}'],lt)
    elif r<.76: # key moves
        e=L.execute('SELECT id,g,n_str FROM t WHERE id>=? ORDER BY id LIMIT 1',(R.randint(1,nextid),)).fetchone()
        if not e: return
        i,g0,ns=e; m=R.random()
        if m<.4:
            g1=R.randint(0,7); dml('move-g',lambda v:[f'UPDATE t_{v} SET g = {g1} WHERE id = {i} AND g = {g0}'],lambda:L.execute('UPDATE t SET g=? WHERE id=?',(g1,i)) and None)
        elif m<.8:
            j=nextid+R.randint(0,3) if intx or snap else R.randint(1,nextid+3); nextid=max(nextid,j+1)
            if L.execute('SELECT 1 FROM t WHERE id=?',(j,)).fetchone(): return
            row=dict(zip(names,L.execute(f"SELECT {', '.join(names)} FROM t WHERE id=?",(i,)).fetchone())); row['id']=j
            def mk(v):
                if v=='c': return [f'DELETE FROM t_c WHERE id = {i}',ins_sql('t_c',[row],names)]
                return [f'UPDATE t_{v} SET id = {j} WHERE id = {i}'+(f' AND g = {g0}' if v=='d' else '')]
            dml('move-id',mk,lambda:L.execute('UPDATE t SET id=? WHERE id=?',(j,i)) and None)
        else:
            u=R.randint(-2**40,2**40); dml('move-u',lambda v:[f'UPDATE t_{v} SET u = {u} WHERE id = {i}'],lambda:L.execute('UPDATE t SET u=? WHERE id=?',(u,i)) and None)
    elif r<.9: # delete
        kp,lp,pv=dpred()
        try: cnt=L.execute('SELECT COUNT(*) FROM t WHERE '+lp,pv).fetchone()[0]
        except sqlite3.Error: return
        if cnt>n*.15: return
        ret=R.random()<.25; rx=['id']+R.sample(names,2); rs=' RETURNING '+', '.join(rx) if ret else ''
        def lt(): cur=L.execute(f'DELETE FROM t WHERE {lp}{rs}',pv); return ([cols[x][0] for x in rx],cur.fetchall()) if ret else None
        dml('delete',lambda v:[f'DELETE FROM t_{v} WHERE {kp(v)}{rs}'],lt)
    elif r<.94: # INSERT SELECT / UPDATE FROM / DELETE USING / SET (subquery)
        m=R.random(); i=R.randint(1,nextid); w=R.randint(1,30)
        if m<.4:
            names2=[x for x in names if x not in('id','u')]; off=nextid; nextid+=w+1
            dml('insert-select',lambda v:[f"INSERT INTO t_{v} (id, u, {', '.join(names2)}) SELECT s.id - {i} + {off}, s.u + {off*2**41}, {', '.join('s.'+x for x in names2)} FROM t_{R.choice(V)} AS s WHERE s.id BETWEEN {i} AND {min(i+w,off-1)}"],lambda:L.execute(f"INSERT INTO t (id, u, {', '.join(names2)}) SELECT id - {i} + {off}, u + {off*2**41}, {', '.join(names2)} FROM t WHERE id BETWEEN {i} AND {min(i+w,off-1)}") and None)
        elif m<.6:
            x=R.choice([z for z in cols if z.startswith('n') and cols[z][0]=='i32']); 
            dml('update-from',lambda v:[f"UPDATE t_{v} SET {x} = t_{v}.g FROM t_a AS z WHERE z.id = t_{v}.id AND z.id BETWEEN {i} AND {i+w} AND z.g > 2"] if v!='a' else [f"UPDATE t_a SET {x} = t_a.g FROM t_b AS z WHERE z.id = t_a.id AND z.id BETWEEN {i} AND {i+w} AND z.g > 2"],lambda:L.execute(f'UPDATE t SET {x} = g WHERE id BETWEEN {i} AND {i+w} AND g > 2') and None) if False else dml('update-sub',lambda v:[f"UPDATE t_{v} SET {x} = (SELECT MIN(s.n_i32) FROM t_{R.choice([z for z in V if z!=v]) if False else v} AS s WHERE s.id >= {i}) WHERE id BETWEEN {i} AND {i+w}"],lambda:L.execute(f'UPDATE t SET {x} = (SELECT MIN(s.n_i32) FROM t AS s WHERE s.id >= {i}) WHERE id BETWEEN {i} AND {i+w}') and None)
        elif m<.8:
            x=R.choice([z for z in cols if z.startswith('n') and cols[z][0]=='str']); g9=R.randint(0,7)
            dml('update-from',lambda v:[f"UPDATE t_{v} SET {x} = 'from' FROM t_{'b' if v=='a' else 'a'} AS z WHERE z.id = t_{v}.id AND z.id BETWEEN {i} AND {i+w} AND t_{v}.g = {g9}"],lambda:L.execute(f"UPDATE t SET {x} = 'from' WHERE id BETWEEN {i} AND {i+w} AND g = {g9}") and None)
        else:
            g9=R.randint(0,7)
            dml('delete-using',lambda v:[f"DELETE FROM t_{v} USING t_{'d' if v!='d' else 'f'} AS z WHERE z.n_i32 = t_{v}.n_i32 AND z.id BETWEEN {i} AND {i+w} AND t_{v}.g = {g9} AND t_{v}.id > {i}"],lambda:L.execute(f"DELETE FROM t WHERE g = {g9} AND id > {i} AND n_i32 IN (SELECT n_i32 FROM t WHERE id BETWEEN {i} AND {i+w})") and None) if R.random()<.01 else None
    else: # delete and put back at the same key
        es=[x[0] for x in L.execute('SELECT id FROM t WHERE id>=? ORDER BY id LIMIT 3',(R.randint(1,nextid),)).fetchall()]
        if not es: return
        rows=[newrow(i) for i in es]; l=', '.join(map(str,es))
        def lt(): L.execute(f'DELETE FROM t WHERE id IN ({l})'); ins_lite(rows,names)
        dml('reinsert',lambda v:[f'DELETE FROM t_{v} WHERE id IN ({l})',ins_sql('t_'+v,rows,names)] if v!='c' else [f"UPDATE t_c SET {', '.join(x+' = '+lit(cols[x][0],r[x]) for x in names if x!='id')} WHERE id = {r['id']}" for r in rows],lt)
def droptmpl():
    global tmpl
    if intx: return
    for t in tmpl: raw('DROP TEMPLATE '+t)
    tmpl=[]
def step_ddl():
    r=R.random(); v=R.choice(V[1:])
    if r<.3 and len(idx[v])<6: mkindex(v,uniq=R.random()<.25)
    elif r<.5 and idx[v]:
        n=R.choice(list(idx[v])); droptmpl(); x=raw(f'DROP INDEX {n}')
        if x[2]: note('ddl','DROP INDEX',x[2])
        else: idx[v].pop(n); 
        if intx: pass
    elif r<.62 and idx[v] and not intx:
        n=R.choice(list(idx[v])); x=raw(R.choice([f'REINDEX INDEX {n}',f'PURGE INDEX {n}']))
        if x[2]: note('ddl','REINDEX/PURGE',x[2])
    elif r<.85 and not intx:
        v=R.choice(['f','f',v]); m=R.random()
        if m<.3 and cab[v]:
            k=R.choice(cab[v]); x=raw(f'DROP CABIN ON t_{v} ({k})'); cab[v].remove(k)
            if x[2]: note('ddl',f'DROP CABIN {k}',x[2])
            return
        if m<.7: k=R.choice([x for x in cols if x not in('id','g')])
        elif m<.8: k=R.choice(['DATE(n_ts)','DATE(q_ts)'] if 'q_ts' in cols else ['DATE(n_ts)'])
        else:
            ps=[]; st=[]
            for x in R.sample([x for x in cols if x not in('id','g')],R.randint(1,2)):
                kx=cols[x][0]; op=R.choice(['=','<','>','>=','!=']); vv=val(kx)
                if R.random()<.8 or cols[x][1]: ps.append(f"{x} {op} {lit(kx,vv)}"); st.append((x,op,kx,vv))
                else: ps.append(f'{x} IS {R.choice(["","NOT "])}NULL'); st.append((ps[-1],None,None,None))
            k=' AND '.join(ps); cabp[k]=st
        x=raw(f'CREATE CABIN ON t_{v} ({k})')
        if x[2]: note('ddl',f'CREATE CABIN {k}',x[2])
        else: cab[v].append(k); hot.append((v,k))
    elif not intx: alter()
views=[]
def mkview():
    g=G(); w=pred(g,'a',1); an=anchor(); vals=[slotval(x,0,an if R.random()<.5 else None) for x in g.slots]; n=f'vw{len(views)}_{R.randint(0,10**6)}'; v=R.choice(V)
    xs=[x for x in cols if x!='id' and (R.random()<.6 or x in('g','q_bool','n_i32','n2_i32','n_str'))]
    sl=', '.join(['a.id']+['a.'+x for x in xs]); k=re.sub(SL+r'(\d+)'+SL,lambda m:lit(kk(g.slots[int(m[1])][0]),vals[int(m[1])]),w)
    e=raw(f'CREATE VIEW {n} AS SELECT {sl} FROM t_{v} AS a WHERE {k}')[2]
    if e: note('ddl','CREATE VIEW '+k,e); return
    def sq(m):
        x=vals[int(m[1])]; return 'NULL' if x is None else repr(x) if isinstance(x,(int,float)) else "'"+x+"'"
    l=re.sub(SL+r'(\d+)'+SL,sq,w).replace('DATE(','KDATE(').replace('SUBSTRING(','substr(')
    L.execute(f'CREATE TEMP VIEW {n} AS SELECT {sl} FROM t AS a WHERE {l}'); views.append((n,['id']+xs))
def dropviews():
    for n,_ in views: raw(f'DROP VIEW {n}'); L.execute(f'DROP VIEW {n}')
    views.clear()
def viewq():
    global NQ
    n,xs=R.choice(views); save=dict(cols); g=G()
    for x in list(cols):
        if x not in xs: cols.pop(x)
    if 'g' not in cols or not {'q_bool','n_i32','n2_i32','n_str'}<=set(cols): cols.clear(); cols.update(save); return
    sv={v:dict(i) for v,i in idx.items()}
    for v in V: idx[v]={k:i for k,i in idx[v].items() if set(i[0]+i[1])<=set(xs)}
    try:
        w=pred(g,'a',1); j=R.random()<.3; x=R.choice(xs); cs=R.sample(xs,min(3,len(xs)))
    finally: cols.clear(); cols.update(save); idx.clear(); idx.update(sv)
    an=anchor() if R.random()<.8 else None; vals=[slotval(z,anc=an) for z in g.slots]
    it=['a.id']+['a.'+z for z in cs]; ks=['i64']+[cols[z][0] for z in cs]; b=f' FROM {n} AS a'
    if j: b+=' JOIN {T} AS b ON b.id = a.id'; it.append('b.u'); ks.append('i64')
    b+=' WHERE '+w; lim=''
    if R.random()<.4: lim=f' ORDER BY a.{x}'+R.choice(['',' DESC'])+', a.id LIMIT 7'
    sql=re.sub(SL+r'(\d+)'+SL,lambda m:lit(kk(g.slots[int(m[1])][0]),vals[int(m[1])]),'SELECT '+', '.join(it)+b).replace('{T}','t_'+R.choice(V))+lim
    ls=re.sub(SL+r'(\d+)'+SL,lambda m:':p'+m[1],'SELECT '+', '.join(it)+b).replace('{T}','t').replace('DATE(','KDATE(').replace('SUBSTRING(','substr(')+re.sub(r' DESC,',' DESC NULLS FIRST,',lim) 
    if lim and ' DESC,' not in lim: ls=ls.replace(f' ORDER BY a.{x},',f' ORDER BY a.{x} NULLS LAST,')
    want=L.execute(ls,{f'p{i}':z for i,z in enumerate(vals)}).fetchall(); rows,_,e=raw(sql); NQ+=1; MODES['view']=MODES.get('view',0)+1
    if e: note('view',sql,e); return
    got=[tuple(norm(k,z) for k,z in zip(ks,r)) for r in rows]
    if (got!=want) if lim else (sorted(map(repr,got))!=sorted(map(repr,want))): report('view',n,sql,want,got)
def alter():
    dropviews()
    endsnap(); droptmpl(); global nadd
    r=R.random(); used={x for v in V for n,cv,_ in idx[v].values() for x in n+cv}|{x for v in V for k in cab[v] for x in re.findall(r'\w+',k)}
    free=[x for x in cols if x.startswith(('q_','x')) and x not in used]
    if r<.45 and sum(x.startswith('x') for x in cols)<3:
        nadd+=1; k=R.choice(list(TYPES)); x=f'x{nadd}'; ty={'str':'varchar(16)'}.get(k,TYPES[k][0])
        for v in V:
            e=ddl(v,f'ALTER TABLE t_{v} ADD COLUMN {x} {ty} NULL')
            if e:
                note('ddl',f'ADD {ty}',e)
                if v=='a': return
                if 'PURGE' in e.upper() or 'slot' in e:
                    print('ADD diverged',v,e)
                finish(); os._exit(1)
        L.execute(f'ALTER TABLE t ADD COLUMN {x} {sqt(k)}'); cols[x]=(k,False); decl[x]=ty
    elif r<.7 and free:
        x=R.choice(free)
        for v in V:
            e=ddl(v,f'ALTER TABLE t_{v} DROP COLUMN {x}')
            if e:
                if v=='a': return
                finish(); os._exit(1)
        L.execute(f'ALTER TABLE t DROP COLUMN {x}'); cols.pop(x); hot[:]=[h for h in hot if x not in h[1]]
        if R.random()<.6:
            for v in V:
                e=raw(f'PURGE DROPPED COLUMNS FROM t_{v}')[2]
                if e: note('ddl','PURGE DROPPED',e)
    else:
        cand=[x for x in free if cols[x][0] in('i16','i32','i64','dec','date','bool')]
        if not cand: return
        x=R.choice(cand); k=cols[x][0]; to,ty=R.choice({'i16':[('i32','int32'),('i64','int64'),('str','varchar(16)')],'i32':[('i64','int64'),('str','varchar(16)')],'i64':[('str','varchar(16)')],'dec':[('dec','decimal(12,2)'),('dcw','decimal(25,3)')],'date':[('ts','timestamp')],'bool':[('str','varchar(16)')]}[k])
        conv={'str':lambda z:str(z),'i32':lambda z:z,'i64':lambda z:z,'dec':lambda z:z,'dcw':lambda z:str(z*10+DWOFF).zfill(27),'ts':lambda z:z+' 00:00:00.000000'}[to]
        if k=='bool': return
        for v in V:
            e=ddl(v,f'ALTER TABLE t_{v} ALTER COLUMN {x} TYPE {ty}')
            if e:
                note('ddl',f'ALTER TYPE {decl.get(x)} -> {ty}',e)
                if v=='a': return
                finish(); os._exit(1)
        rows=L.execute(f'SELECT id,{x} FROM t').fetchall(); L.execute(f'ALTER TABLE t DROP COLUMN {x}'); L.execute(f'ALTER TABLE t ADD COLUMN {x} {sqt(to)}')
        L.execute('BEGIN'); L.executemany(f'UPDATE t SET {x}=? WHERE id=?',[(None if b is None else conv(b),a) for a,b in rows]); L.execute('COMMIT')
        cols[x]=(to,cols[x][1]); decl[x]=ty
    hotq.clear()
nadd=0; hot=[]; hotq=[]; cabp={}; CRASH=float(os.environ.get('CRASH','0')); NCR=0
DMLP=float(os.environ.get('DMLP','0'))
def crash():
    "kill -9 (or a clean stop) at any point, an open transaction included, then the mount's recovery"
    global c,c2,snap,intx,NCR
    if snap: snap.close(); snap=None
    c2=None; NCR+=1; MODES['restart']=NCR
    if intx: L.execute('ROLLBACK'); intx=False; idx.clear(); idx.update(txidx)
    LOG.write('#CRASH\n')
    time.sleep(.4)  # the relaxed class's drain: a killed process loses no page cache
    srv.kill() if R.random()<.8 else srv.stop()
    srv.start()
    if srv.p.poll() is not None: print('MOUNT FAILED',open(srv.d+'/out.txt').read()[-900:]); finish(); os._exit(1)
    c=srv.c(); prep.clear(); full(L,c,'1')
def full(l,conn,tag):
    cs=list(cols) if tag=='1' else snapcols; ks=[cols[x][0] for x in cs]; want=l.execute(f"SELECT {', '.join(cs)} FROM t ORDER BY id").fetchall()
    for v in V:
        sql=f"SELECT {', '.join(cs)} FROM t_{v} ORDER BY id"; rows,_,e=raw(sql,conn,tag)
        if e: note('full',sql,e); continue
        got=[tuple(norm(k,x) for k,x in zip(ks,r)) for r in rows]
        if got!=[tuple(r) for r in want]:
            report(('snap-' if tag=='2' else '')+'fullstate',v,sql,want,got)
            if tag=='1': LOG.flush(); finish(); os._exit(1)
snap=None; snapcols=None; snapn=0
def startsnap():
    global snap,c2,snapcols,snapn
    if c2 is None: c2=srv.c()
    if raw(R.choice(['BEGIN ISOLATION LEVEL REPEATABLE READ','BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY']),c2,'2')[2]: return
    raw('SELECT a.id FROM t_a AS a WHERE a.id = 1',c2,'2'); snap=sqlite3.connect(':memory:',isolation_level=None); L.backup(snap); setup_sqlite(snap); snapcols=list(cols); snapn=R.randint(10,60)
def endsnap():
    global snap
    if snap: full(snap,c2,'2'); raw('COMMIT',c2,'2'); snap.close(); snap=None
def cabq(v,k):
    "a query of a cabin's own shape"
    q=Q(); g=G(); q.exact=False; q.jorder=None; q.jlimit=None; q.order=None; q.limit=None; q.single=True; q.items=[('a.id','i64'),('a.u','i64')]; q.kinds=None
    if k.startswith('DATE('):
        x=k[5:-1]; w=R.choice([f"DATE(a.{x}) = {g.slot('date')}",f"a.{x} BETWEEN {g.slot('ts')} AND {g.slot('ts')}"])
        g.slots=[(s if R.random()<2 else s) for s in g.slots]
    elif k in cols: w=f'a.{k} = {g.slot(cols[k][0])}' if R.random()<.7 else f'a.{k} IN ({g.slot(cols[k][0])}, {g.slot(cols[k][0])})'
    else:
        st=cabp[k][:]; R.shuffle(st); w=' AND '.join('a.'+x+('' if op is None else f" {op} {g.slot(('fix',kx,vv))}") for x,op,kx,vv in st)
    if R.random()<.3: w+=' AND '+atom(g,'a')
    if k in cols and R.random()<.2: q.items=[('a.id','i64'),('b.id','i64')]; q.body=f" FROM @1@ AS a JOIN @0@ AS b ON b.{k} = a.{k} WHERE a.id BETWEEN {g.slot('id')} AND {g.slot('id')}" if False else f' FROM @0@ AS a JOIN @1@ AS b ON b.{k} = a.{k} WHERE {w}'; q.single=False
    else: q.body=f' FROM @0@ AS a WHERE {w}'
    q.slots=g.slots; return q
# predicate-cabin literals are KDS text: the oracle needs them translated
def litefix(q): return q
# ------------------------------------------------------------------ main
t0=time.time()
if __name__=='__main__':
    while nextid<=NROWS:
        m=min(200,NROWS-nextid+1); rows=[newrow(i) for i in range(nextid,nextid+m)]; R.shuffle(rows); nextid+=m; names=list(cols)
        for v in V: must(ins_sql('t_'+v,rows,names))
        ins_lite(rows,names)
    for x in('n_i32','n_str','n_dec','n_date','n_uid','n_bya','n_chr','n_ts','n_i16','n_flt'): L.execute(f'CREATE INDEX l_{x} ON t({x})')
    for v in 'bcde':
        for _ in range(R.randint(1,4)): mkindex(v,uniq=R.random()<.25)
    for _ in range(4):
        k=R.choice([x for x in cols if x not in('id','g')]); 
        if not raw(f'CREATE CABIN ON t_f ({k})')[2] and k not in cab['f']: cab['f'].append(k); hot.append(('f',k))
    full(L,c,'1'); it=0; txn_left=0; txidx=None
    while time.time()-t0<SECS:
        it+=1; r=R.random()
        if CRASH and R.random()<CRASH: crash(); txn_left=0; continue
        if intx:
            txn_left-=1
            if txn_left<=0:
                ok=R.random()<.5; end(ok)
                if not ok and not intx: idx.clear(); idx.update(txidx)
                full(L,c,'1')
        elif r<.06: txidx={v:dict(i) for v,i in idx.items()}; begin(); txn_left=R.randint(3,40)
        if not intx and txidx is not None and txn_left>0: idx.clear(); idx.update(txidx); txn_left=0  # the transaction was lost to a refusal
        if snap:
            snapn-=1
            if snapn<=0: endsnap()
        elif r<.1 and not intx and os.environ.get('SNAP','1')=='1': startsnap()
        if R.random()<DMLP or r<.3: step_dml()
        elif r<.345:
            step_ddl()
            if intx and raw('SELECT a.id FROM t_a AS a WHERE a.id = 1')[2]: raw('ROLLBACK'); L.execute('ROLLBACK'); intx=False
        elif r<.37 and not intx and len(views)<5 and R.random()<.3: mkview()
        elif r<.37 and views:
            viewq()
            if intx and raw('SELECT a.id FROM t_a AS a WHERE a.id = 1')[2]: raw('ROLLBACK'); L.execute('ROLLBACK'); intx=False
        elif hot and r<.5:
            v,k=R.choice(hot); 
            check(cabq(v,k),v,L,c,'1',R.randint(1,5))
        else:
            if hotq and R.random()<.4: q,v=R.choice(hotq)
            else:
                v=R.choice(V[1:]+['a']); q=mkquery(v); hotq.append((q,v)); 
                if len(hotq)>25: hotq.pop(R.randrange(len(hotq)))
            check(q,v,L,c,'1',R.choice([1,1,2,4]))
            if snap and R.random()<.5: check(q,v,snap,c2,'2',1)
        if it%60==0 and not intx: full(L,c,'1')
        if sum(x[0] for x in DIFF.values())>int(os.environ.get('STOP','40')): break
    if intx: end(True)
    endsnap(); full(L,c,'1'); finish()
