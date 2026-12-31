import os,sys,random,subprocess,threading,time,socket,shutil
sys.path.insert(0,os.path.expanduser('~/bench-runs/plan-ag-001-s4/review/src/tools'))
import kwp
BIN=sys.argv[1]; SEED=int(sys.argv[2]); FORM=sys.argv[3]; ROWS=int(sys.argv[4]); SECS=int(sys.argv[5]); CORES=int(sys.argv[6])
R=random.Random(SEED)
W=os.path.expanduser(f'~/bench-runs/plan-ag-001-s4/review/run-{SEED}-{FORM}')
shutil.rmtree(W,ignore_errors=True); os.makedirs(W)
s=socket.socket(); s.bind(('127.0.0.1',0)); port=s.getsockname()[1]; s.close()
open(W+'/k.conf','w').write(f'data_file={W}/kds.db\nbuffer_pool_frames=16384\ncores={CORES}\nport={port}\ndurability=relaxed\nlog_dir={W}\nlog_level=warn\nindex_purge_driver=on\n')
P=subprocess.Popen([BIN,'--config',W+'/k.conf'],stdout=open(W+'/out','w'),stderr=subprocess.STDOUT)
def conn():
    for _ in range(300):
        try: return kwp.Connection('127.0.0.1',port,timeout=120)
        except OSError: time.sleep(.1)
    raise SystemExit('no server')
cut="'"+'k'*32
TY={ 'i8':('int8',['-128','127','0','-1','5']),'i16':('int16',['-32768','32767','0','-1']),
 'i32':('int32',['-2147483648','2147483647','0','-7']),
 'i64':('int64',['-9223372036854775807','9223372036854775807','0','-1','255','256']),
 'bo':('bool',['1','0']),'da':('date',["'1969-12-31'","'1970-01-01'","'2026-12-30'"]),
 'tst':('timestamp',["'1969-12-31 23:59:59'","'1970-01-01 00:00:00'","'2026-12-30 00:00:00'"]),
 'de':('decimal(10,2)',['-1.50','0.00','99999999.99']),'dw':('decimal(30,4)',['-1.5000','0.0000','12345678901234567890.0001']),
 'uu':('uuid',["'00000000-0000-0000-0000-000000000000'","'ffffffff-ffff-ffff-ffff-ffffffffffff'","'0f000000-0000-0000-0000-000000000001'"]),
 'fl':('float64',['-1.5','0.0','2.25','-1000000.0']),
 'vs':('varchar',["''","'a'",cut+"'",cut+"1'",cut+"2'",'\'k\'',"'\u00ff\u00ff'"]),
 'c5':('char(5)',["'a'","'ab'","'abcde'","'zzzzz'"]),'c60':('char(60)',[cut+"1'",cut+"2'","'q'"]),
 'by':('bytea',["''","'ff'","'ffff'","'"+'ff'*32+"'","'"+'ff'*32+"01'","'00'","'0000'"]),
 'fr':('int64',None)}
cols=list(TY)
idx=[]
def val(c,rng=R):
    if c=='fr': return str(rng.randrange(700))
    return rng.choice(TY[c][1])
def b(rng=R): return str(rng.randrange(0,300))
def row(i,rng=R): return '('+', '.join([str(i)]+[val(c,rng) for c in cols]+[b(rng),b(rng),str(rng.randrange(5)),"'"+rng.choice(['x','yy','x'*40+'1','x'*40+'2'])+"'"])+')'
A=conn()
def ex(c,q):
    r,t,e=c.fetch(q)
    if e: raise RuntimeError(q[:300]+' -> '+str(e))
    return r
try:
    ex(A,f"CREATE TABLE w (id int64 PRIMARY KEY, {', '.join(c+' '+TY[c][0] for c in cols)}, b int64, d int64, c int64, s varchar) {FORM}")
    for n,c in enumerate(cols):
        cov=' COVERING (c, s)' if n%3==0 else (' COVERING (d)' if n%3==1 else '')
        for q in [f"CREATE INDEX w_{c} ON w ({c}, b){cov}"]+([f"CREATE INDEX w3_{c} ON w ({c}, b, d)"] if n%2 else [f"CREATE INDEX ws_{c} ON w ({c}, s, b)"]):
            try: ex(A,q); idx.append((q.split()[2],c, q.split('(')[1].split(')')[0].replace(' ','').split(',')))
            except RuntimeError as e: print('SKIPPED',e)
    i=1
    while i<=ROWS:
        ex(A,'INSERT INTO w VALUES '+', '.join(row(j) for j in range(i,min(i+200,ROWS+1)))); i+=200
    print('loaded',len(idx),'indexes',flush=True)
    stop=False; wr=[0,0]; nextid=[ROWS+1]
    def writer(k):
        rng=random.Random(SEED*100+k); c=conn()
        while not stop:
            j=rng.randrange(1,ROWS+1); op=rng.random()
            if op<.5:
                x=rng.choice(cols); q=f"UPDATE w SET {x} = {val(x,rng)}, b = {b(rng)} WHERE id = {j}"
            elif op<.6: q=f"UPDATE w SET s = 'mm', c = {rng.randrange(5)} WHERE id = {j}"
            elif op<.8: q=f"DELETE FROM w WHERE id = {j}"
            elif op<.95: q='INSERT INTO w VALUES '+row(j,rng)
            else:
                b0=ROWS+1+k*10**6+wr[0]*20; q='INSERT INTO w VALUES '+', '.join(row(b0+z,rng) for z in range(15))
            tx=rng.random()<.15
            if tx: c.fetch('BEGIN')
            _,_,e=c.fetch(q); wr[1 if e else 0]+=1
            if tx: c.fetch(rng.choice(['ROLLBACK','COMMIT']))
    def purger():
        c=conn(); 
        while not stop:
            e=c.fetch('PURGE INDEX '+R.choice(idx)[0])[2]; pur[1 if e else 0]+=1; time.sleep(.2)
    pur=[0,0]
    T=[threading.Thread(target=writer,args=(k,)) for k in range(3)]+[threading.Thread(target=purger)]
    [t.start() for t in T]
    st={'cmp':0,'rows':0,'fell':0,'held':0,'bad':0,'unmet':0,'err':0}; lk=threading.Lock()
    def reader(k):
        rng=random.Random(SEED*7+k); c=conn()
        if k%2: ex(c,'SET PRIORITY ANALYTIC')
        end=time.time()+SECS
        while time.time()<end:
            ex(c,'BEGIN ISOLATION LEVEL REPEATABLE READ')
            ex(c,'SELECT COUNT(*) FROM w WHERE id = 1')
            for _ in range(rng.randrange(2,9)):
                name,lead,ks=rng.choice(idx); w=[]
                k2=ks[1]
                def cond(col):
                    if col=='s': v=lambda:"'"+rng.choice(['x','yy','x'*40+'1','x'*40+'2','mm','a'])+"'"
                    else: v=lambda:str(rng.randrange(-5,305))
                    z=rng.random()
                    if z<.3: return f'{col} = {v()}'
                    if z<.5: return f'{col} BETWEEN {v()} AND {v()}'
                    if z<.6: return f'{col} > {v()} AND {col} < {v()}'
                    if col=='s': return f'{col} {rng.choice(["<","<=",">",">="])} {v()}'
                    if z<.7: x=rng.randrange(280); return f'{col} >= {x} AND {col} <= {x+20}'
                    return f'{col} {rng.choice(["<","<="])} {rng.randrange(20)}' if z<.85 else f'{col} {rng.choice([">",">="])} {rng.randrange(280,300)}'
                w=[cond(k2)]
                if len(ks)>2 and rng.random()<.6: w.append(cond(ks[2]))
                if rng.random()<.3 and lead!='bo': w.append(f'{lead} {rng.choice(["!=","<",">=",">","<="])} {val(lead,rng)}')
                if rng.random()<.25: w.append(f'c = {rng.randrange(5)}')
                if rng.random()<.15: w.append(f'id < {rng.randrange(ROWS)}')
                rng.shuffle(w); W_=' AND '.join(w)
                z=rng.random(); lim=False
                if z<.45: q=f'SELECT id, {lead}, b, d, c FROM w WHERE {W_}'
                elif z<.55: q=f'SELECT COUNT(*), SUM(id), SUM(b) FROM w WHERE {W_}'
                elif z<.65: q=f'SELECT id FROM w WHERE {W_} ORDER BY id'
                elif z<.75: q=f'SELECT id, b FROM w WHERE {W_} ORDER BY b, id'
                elif z<.85 and FORM=='BTREE': q=f'SELECT id FROM w WHERE {W_} LIMIT {rng.randrange(1,40)} OFFSET {rng.randrange(4)}'
                elif z<.93 and FORM=='BTREE': q=f'SELECT id, b FROM w WHERE {W_} ORDER BY {rng.choice(["b","b DESC","id DESC","id"])} LIMIT {rng.randrange(1,40)}'
                else: q=f'SELECT id, d FROM w WHERE {W_}'
                try: want=ex(c,q+' PLAN STRICT (ACCESS w SCAN)')
                except RuntimeError as e:
                    with lk: st['err']+=1; print('SCANERR',e,flush=True)
                    c.fetch('ROLLBACK'); break
                for cap in rng.sample(['',' CAP 3',f' CAP {rng.randrange(1,3000)}',' CAP 1000000'],2):
                    p=q+f' PLAN STRICT (ACCESS w INDEX {name} (SKIP){cap})'
                    g,_,e=c.fetch(p)
                    with lk:
                        st['cmp']+=1
                        if e:
                            if 'PLAN' in str(e).upper() and 'STRICT' in str(e): st['unmet']+=1
                            else: st['err']+=1; print('ERR',str(e)[:300],p,flush=True)
                            continue
                        st['rows']+=len(want)
                        x,y=(sorted(map(str,g)),sorted(map(str,want))) if FORM=='HEAP' and 'ORDER' not in q else (g,want)
                        if x!=y:
                            st['bad']+=1; print('MISMATCH',len(x),len(y),p,'missing',[r for r in y if r not in x][:3],'extra',[r for r in x if r not in y][:3],flush=True)
                if rng.random()<.2:
                    a=c.fetch('ANALYZE '+p)[0]; t=str(a)
                    with lk:
                        if 'cap_declined=1' in t: st['fell']+=1
                        elif 'skip_values=' in t: st['held']+=1
            c.fetch('COMMIT')
    Q=[threading.Thread(target=reader,args=(k,)) for k in range(4)]
    [t.start() for t in Q]; [t.join() for t in Q]
    stop=True; [t.join() for t in T]
    print(FORM,SEED,st,'writes ok/refused',wr,'purges',pur,'alive',P.poll() is None)
finally:
    stop=True
    P.terminate(); P.wait(60); print('exit',P.returncode)
