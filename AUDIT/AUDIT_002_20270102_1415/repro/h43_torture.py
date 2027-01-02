"""Self-checking crash and snapshot torture. usage: torture.py <seed> <seconds> [key=value ...]
conf keys go to the server; names starting with _ are the harness's."""
import sys,os,random,time,pickle,multiprocessing as mp,collections,re
from h43_lib import *
STR=1000000
seed=int(sys.argv[1]); budget=float(sys.argv[2])
opt=dict(a.split('=',1) for a in sys.argv[3:])
H={k[1:]:v for k,v in opt.items() if k[0]=='_'}; conf={k:v for k,v in opt.items() if k[0]!='_'}
NW=int(H.get('workers',3)); NK=int(H.get('keys',200)); PORT=int(H.get('port',27300))
LENS=[int(x) for x in H.get('lens','300,300,300,300,300,301,900,900,10,16,17,2000,7000,8150,9000,25000,-1').split(',')]
NAME=H.get('name',f'run{seed}')
TB=H.get('tables','tb,th,tk,te').split(',')
ICOLS=lambda t:{'tk':'c,','te':'g,'}.get(t,'')+COLS
def norm(e): return re.sub(r'\d+','#',str(e))[:170]
def mk(rng,t,w,seq,i,u):
    L=rng.choice(LENS); M=rng.choice(LENS)
    tag=f'{t}/{w}/{seq}/{i}'
    hb=None if M<0 else (gen(tag,8).encode().hex()+hashlib.md5(tag.encode()).hexdigest()*(min(M,9000)//16+1))[:2*min(M,9000)]
    c=rng.randrange(1000)
    return dict(k=w*1000+rng.randrange(12),u=u,n=seq,v=None if L<0 else gen(tag,L),b=hb,e=[w,seq%1000000,i%1000]+[c]*21)
def worker(w,sd,port,state,seq,tend,q,mode):
    """state: table -> key -> row dict. History returned: [(seq, {t:{key:desc|None}}, acked)]"""
    rng=random.Random(sd); hist=[]; errs=collections.Counter(); bad=[]
    c=None; lastq=''
    try:
        c=kwp.Connection('127.0.0.1',port,timeout=60)
        def ex(sql):
            rows,tag,err=c.fetch(sql)
            return rows,tag,err
        while time.time()<tend:
            seq+=1
            ch={}   # t -> key -> row|None
            def cur(t,i):
                if t in ch and i in ch[t]: return ch[t][i]
                return state[t].get(i)
            def live(t):
                s={i for i in state[t] if i%STR}
                for i,r in ch.get(t,{}).items():
                    if i%STR:
                        (s.add if r is not None else s.discard)(i)
                return sorted(s)
            def freeu(t):
                used={r['u'] for i,r in state[t].items() if ch.get(t,{}).get(i,r) is not None and i not in ch.get(t,{})}
                used|={r['u'] for r in ch.get(t,{}).values() if r is not None}
                while True:
                    u=w*STR+rng.randrange(1,3*NK)
                    if u not in used: return u
            auto=rng.random()<0.3
            failed=None; stm=[]
            def run(sql):
                stm.append(sql[:160])
                return ex(sql)
            touched=[]
            if auto:
                t=rng.choice(TB); L=live(t); ks=rng.sample(L,min(len(L),rng.randrange(1,5)))
                hk=w*STR
                r=mk(rng,t,w,seq,0,0)
                ch[t]={}
                for i in ks+[hk]:
                    o=dict(state[t][i]); o['v']=r['v']; o['n']=seq; ch[t][i]=o
                if t=='tk': pred='('+' OR '.join('('+keypred(t,i)+')' for i in ks+[hk])+')'
                elif t=='te': pred='('+' OR '.join('('+keypred(t,i)+')' for i in ks+[hk])+')'
                else: pred='id IN ('+','.join(map(str,ks+[hk]))+')'
                sql=f"UPDATE {t} SET v = {lit(r['v'])}, n = {seq} WHERE {pred}"
                ent=[seq,{t:{i:desc(x) for i,x in ch[t].items()}},False]
                hist.append(ent); lastq=sql[:200]
                rows,tag,err=run(sql)
                if err is not None:
                    hist.pop(); errs['auto '+norm(err)]+=1
                    if getattr(err,'code',0) and 'UNKNOWN' in str(err): raise ConnectionError('unknown outcome')
                    continue
                m=re.search(r'(\d+)',tag)
                if m and int(m.group(1))!=len(ks)+1: bad.append(('autotag',w,seq,t,tag,len(ks)+1,sql[:300]))
                ent[2]=True
                for i,x in ch[t].items(): state[t][i]=x
                errs['ok']+=1
                continue
            iso='REPEATABLE READ' if rng.random()<0.3 else 'READ COMMITTED'
            _,_,err=ex('BEGIN ISOLATION LEVEL '+iso)
            if err is not None: errs['begin '+norm(err)]+=1; ex('ROLLBACK'); continue
            wantroll=rng.random()<0.2
            headfirst=rng.random()<0.5
            tabs=rng.sample(TB,rng.randrange(1,min(3,len(TB)+1)))
            def head(t):
                i=w*STR; o=dict(state[t][i]); r=mk(rng,t,w,seq,0,0); o.update(n=seq,v=r['v'])
                ch.setdefault(t,{})[i]=o
                return run(f"UPDATE {t} SET n = {seq}, v = {lit(r['v'])} WHERE {keypred(t,i)}")[2]
            for t in tabs:
                if headfirst:
                    failed=head(t)
                    if failed is not None: break
                for _ in range(rng.randrange(1,6)):
                    L=live(t); d=ch.setdefault(t,{})
                    act=rng.random()
                    fill=len(L)/NK
                    if act<0.30 and fill<1 or len(L)<5:
                        # insert, often of a deleted key
                        n=rng.choice((1,1,1,4)); keys=[]
                        while len(keys)<n:
                            i=w*STR+rng.randrange(1,2*NK)
                            if cur(t,i) is None and i not in keys: keys.append(i)
                        vals=[]
                        for i in keys:
                            r=mk(rng,t,w,seq,i,freeu(t)); d[i]=r; vals.append(insval(t,i,r))
                        failed=run(f"INSERT INTO {t} ({ICOLS(t)}) VALUES "+', '.join(vals))[2]
                    elif act<0.62:
                        i=rng.choice(L); o=dict(cur(t,i)); r=mk(rng,t,w,seq,i,0)
                        if rng.random()<0.5 and o['v'] is not None:  # same length as it stands
                            r['v']=gen(f'{t}/{w}/{seq}/{i}s',len(o['v']))
                        sets=[f'n = {seq}',f"v = {lit(r['v'])}"]; o.update(n=seq,v=r['v'])
                        if rng.random()<0.4: o['b']=r['b']; sets.append(f"b = {litb(r['b'])}")
                        if rng.random()<0.4: o['e']=r['e']; sets.append(f"e = {litv(r['e'])}")
                        if rng.random()<0.3: o['k']=r['k']; sets.append(f"k = {r['k']}")
                        if rng.random()<0.3: o['u']=freeu(t); sets.append(f"u = {o['u']}")
                        d[i]=o
                        failed=run(f"UPDATE {t} SET {', '.join(sets)} WHERE {keypred(t,i) if rng.random()<0.7 else 'u = '+str(cur_u(state,ch,t,i,o))}")[2] if False else run(f"UPDATE {t} SET {', '.join(sets)} WHERE {keypred(t,i)}")[2]
                    elif act<0.72:
                        k=w*1000+rng.randrange(12); ms=[i for i in L if cur(t,i)['k']==k]
                        nk=w*1000+rng.randrange(12)
                        for i in ms: o=dict(cur(t,i)); o.update(k=nk,n=o['n']+1); d[i]=o
                        rows,tag,failed=run(f"UPDATE {t} SET k = {nk}, n = n + 1 WHERE k = {k}")
                        if failed is None:
                            m=re.search(r'(\d+)',tag)
                            if int(m.group(1))!=len(ms): bad.append(('kupd',w,seq,t,tag,len(ms),list(stm)))
                    elif act<(0.84 if H.get('vidx') else 0.90):
                        if rng.random()<0.6:
                            i=rng.choice(L); d[i]=None
                            failed=run(f"DELETE FROM {t} WHERE {keypred(t,i)}")[2]
                        elif rng.random()<0.5:
                            k=w*1000+rng.randrange(12); ms=[i for i in L if cur(t,i)['k']==k]
                            for i in ms: d[i]=None
                            rows,tag,failed=run(f"DELETE FROM {t} WHERE k = {k}")
                            if failed is None and int(re.search(r'(\d+)',tag).group(1))!=len(ms): bad.append(('kdel',w,seq,t,tag,len(ms),list(stm)))
                        else: # a run of keys: empties leaves
                            a=rng.choice(L); ms=[i for i in L if a<=i<a+40]
                            if t in('tb','th'):
                                for i in ms: d[i]=None
                                rows,tag,failed=run(f"DELETE FROM {t} WHERE id >= {a} AND id < {a+40}")
                                if failed is None and int(re.search(r'(\d+)',tag).group(1))!=len(ms): bad.append(('rdel',w,seq,t,tag,len(ms),list(stm)))
                    elif act<(0.88 if H.get('vidx') else 0.95) and t in('tb','te'):
                        i=rng.choice(L); j=w*STR+rng.randrange(1,2*NK)
                        if cur(t,j) is None and j!=i:
                            o=dict(cur(t,i)); d[i]=None; d[j]=o
                            s='id = %d'%j if t=='tb' else 'g = %d, id = %d'%(j%5,j)
                            failed=run(f"UPDATE {t} SET {s} WHERE {keypred(t,i)}")[2]
                    else:
                        i=rng.choice(L); r=cur(t,i)
                        if H.get('vidx') and r['v'] is not None and rng.random()<0.7:
                            col=rng.choice(('v','kv','kb'))
                            if col=='kb' and r['b'] is None: col='v'
                            hit=lambda x: {'v':lambda:x['v']==r['v'],'kv':lambda:x['v']==r['v'] and x['k']==r['k'],'kb':lambda:x['b']==r['b'] and x['k']==r['k']}[col]()
                            w_={'v':f"v = {lit(r['v'])} PLAN (ACCESS {t} INDEX {t}_v)",'kv':f"k = {r['k']} AND v = {lit(r['v'])} PLAN (ACCESS {t} INDEX {t}_kc)",'kb':f"k = {r['k']} AND b = {litb(r['b'])} PLAN (ACCESS {t} INDEX {t}_kb)"}[col]
                            rows,_,failed=run(f"SELECT {COLS} FROM {t} WHERE {w_}")
                            if failed is None:
                                want=sorted((j,desc(cur(t,j))) for j in L+[w*STR] if hit(cur(t,j)))
                                if sorted(rowdesc(x) for x in rows)!=want: bad.append(('valueread',col,w,seq,t,i,[rowdesc(x) for x in rows],want,list(stm)))
                            if failed is not None: break
                            continue
                        rows,_,failed=run(f"SELECT {COLS} FROM {t} WHERE {keypred(t,i)}" if rng.random()<0.5 else f"SELECT {COLS} FROM {t} WHERE u = {r['u']}")
                        if failed is None and [rowdesc(x) for x in rows]!=[(i,desc(r))]:
                            bad.append(('pointread',w,seq,t,i,[rowdesc(x) for x in rows],desc(r),list(stm)))
                    if failed is not None: break
                if failed is not None: break
                if not headfirst:
                    failed=head(t)
                    if failed is not None: break
            if failed is not None:
                errs[norm(failed)]+=1
                if re.search('already|ALREADY|orrupt|CORRUPT|INTERNAL|nternal|not found',str(failed)): bad.append(('err',w,seq,str(failed)[:300],list(stm)))
                ex('ROLLBACK'); continue
            if wantroll:
                _,_,err=ex('ROLLBACK'); errs['rollback' if err is None else 'rberr '+norm(err)]+=1
                continue
            ent=[seq,{t:{i:(None if x is None else desc(x)) for i,x in m.items()} for t,m in ch.items()},False]
            hist.append(ent)
            _,tag,err=ex('COMMIT')
            if err is not None:
                errs['commit '+norm(err)]+=1
                if 'UNKNOWN' in str(err): raise ConnectionError('unknown')
                hist.pop(); ex('ROLLBACK'); continue
            ent[2]=True; errs['ok']+=1
            for t,m in ch.items():
                for i,x in m.items():
                    if x is None: state[t].pop(i,None)
                    else: state[t][i]=x
    except (OSError,ConnectionError,EOFError) as e:
        errs['gone '+type(e).__name__+(' timeout' if 'timed' in str(e) else '')]+=1
    except Exception as e:
        import traceback; bad.append(('harness',traceback.format_exc()[-900:]))
    q.put(('w',w,hist,dict(errs),bad,seq,state))
def paths(t):
    p=[f"SELECT {COLS} FROM {t}"]*2
    p+=[f"SELECT {COLS} FROM {t} WHERE k >= 0 PLAN (ACCESS {t} INDEX {t}_k)",f"SELECT {COLS} FROM {t} WHERE u >= 0 PLAN (ACCESS {t} INDEX {t}_u)"]
    p+=[f"SELECT {COLS} FROM {t} WHERE u >= 0 ORDER BY u DESC LIMIT 1000000",f"SELECT {COLS} FROM {t} WHERE k >= 0 ORDER BY k LIMIT 1000000"]
    if t in('tb','th'): p+=[f"SELECT {COLS} FROM {t} ORDER BY id DESC LIMIT 1000000",f"SELECT {COLS} FROM {t} WHERE id > 0 ORDER BY id LIMIT 1000000",f"SELECT {COLS} FROM {t} WHERE id > 0"]
    if t=='te': p+=[f"SELECT {COLS} FROM {t} ORDER BY g DESC, id DESC LIMIT 1000000",f"SELECT {COLS} FROM {t} ORDER BY g, id LIMIT 1000000"]
    if t=='tk': p+=[f"SELECT {COLS} FROM {t} WHERE c >= 'a' ORDER BY c LIMIT 1000000"]
    if H.get('vidx'): p+=[f"SELECT {COLS} FROM {t} WHERE k >= 0 PLAN (ACCESS {t} INDEX {t}_kc)",f"SELECT {COLS} FROM {t} WHERE k >= 0 PLAN (ACCESS {t} INDEX {t}_kb)"]
    return p
def collect(rows,bad,what):
    d={}
    for x in rows:
        i,r=rowdesc(x)
        if i in d: bad.append(('twice',what,i,d[i],r))
        d[i]=r
    return d
def reader(rid,sd,port,tend,q):
    rng=random.Random(sd); snaps=[]; bad=[]; errs=collections.Counter()
    try:
        c=kwp.Connection('127.0.0.1',port,timeout=60)
        while time.time()<tend:
            m=rng.random()
            if m<0.35:
                t=rng.choice(TB); s=rng.choice(paths(t))
                rows,_,err=c.fetch(s)
                if err is not None: errs[norm(err)+s]+=1; continue
                snaps.append((s,{t:collect(rows,bad,s)})); errs['rc']+=1
            elif m<0.55: # paused portal
                t=rng.choice(TB); s=rng.choice(paths(t)); rows=[]
                port_='z'; W_=kwp._Writer
                c.sock.sendall(kwp.frame(kwp.C_PARSE,W_().s('').text(s).take())+kwp.frame(kwp.C_BIND,W_().s(port_).s('').u16(0).take())+kwp.frame(kwp.C_EXECUTE,W_().s(port_).u32(rng.choice((7,60,150))).take()))
                fields=[]; err=None
                while True:
                    ft,_,pl=c._recv_frame()
                    if ft==kwp.S_ROW_DESC: fields=c._row_desc(pl)
                    elif ft==kwp.S_ROW_BATCH: rows+=c._row_batch(pl,len(fields))
                    elif ft==kwp.S_PORTAL_SUSPENDED:
                        time.sleep(rng.choice((0,0.02,0.15)))
                        c._send(kwp.C_CONTINUE,W_().s(port_).u32(rng.choice((7,60,150))).take())
                    elif ft==kwp.S_COMPLETE: break
                    elif ft==kwp.S_ERROR: err=c._error(pl); break
                c.sock.sendall(kwp.frame(kwp.C_CLOSE,W_().u8(2).s(port_).take())+kwp.frame(kwp.C_SYNC))
                while c._recv_frame()[0]!=kwp.S_READY: pass
                if err is not None: errs['portal '+norm(err)]+=1; continue
                rr=[[None if v is None else kwp.render_value(f,v) for f,v in zip(fields,r)] for r in rows]
                snaps.append(('PORTAL '+s,{t:collect(rr,bad,'PORTAL '+s)})); errs['portal']+=1
            else:
                _,_,err=c.fetch('BEGIN ISOLATION LEVEL REPEATABLE READ'+rng.choice((' READ ONLY','')))
                if err is not None: errs['b '+norm(err)]+=1; continue
                first={}; ok=True; t1=time.time()+rng.choice((0.1,0.5,1.5))
                rnd=0
                while ok and (rnd<2 or time.time()<t1):
                    for t in rng.sample(TB,len(TB)):
                        s=rng.choice(paths(t)); rows,_,err=c.fetch(s)
                        if err is not None: errs['rr '+norm(err)]+=1; ok=False; break
                        d=collect(rows,bad,'RR '+s)
                        if t not in first: first[t]=d; fs=s
                        elif d!=first[t]:
                            df=[(i,first[t].get(i),d.get(i)) for i in set(d)|set(first[t]) if d.get(i)!=first[t].get(i)]
                            bad.append(('rrdiff',t,s,rnd,len(df),df[:4]))
                    rnd+=1
                    time.sleep(rng.choice((0,0.05,0.2)))
                if ok: snaps.append(('RR',first)); errs['rr']+=1
                c.fetch('ROLLBACK')
    except (OSError,ConnectionError,EOFError) as e: errs['gone '+type(e).__name__]+=1
    except Exception as e:
        import traceback; bad.append(('harness',traceback.format_exc()[-900:]))
    q.put(('r',rid,snaps,dict(errs),bad,0,None))
def ddl(sd,port,tend,q,tabs,nxt):
    """tabs: name -> (rows, status) status live|dropped|maybe"""
    rng=random.Random(sd); errs=collections.Counter(); bad=[]
    try:
        c=kwp.Connection('127.0.0.1',port,timeout=60)
        while time.time()<tend:
            m=rng.random(); live=[t for t,s in tabs.items() if s[1]=='live']
            if m<0.4 or not live:
                nxt+=1; t=f'd{nxt}'; n=rng.choice((3,30)); kind=rng.choice(('BTREE','HEAP')); intx=rng.random()<0.6
                seqs=[f"CREATE TABLE {t} (id int64 PRIMARY KEY, k int64, v varchar(16)) {kind}"]
                if rng.random()<0.5: seqs.append(f"CREATE INDEX {t}_k ON {t}(k)")
                seqs.append(f"INSERT INTO {t} VALUES "+', '.join(f"({i}, {i%5}, '{gen(t+'/'+str(i),rng.choice((12,300,300,9000)))}')" for i in range(1,n+1)))
                if rng.random()<0.3: seqs.append(f"DROP TABLE {t}")
                roll=intx and rng.random()<0.3
                final='dropped' if seqs[-1].startswith('DROP') else 'live'
                tabs[t]=(n,'maybe')
                if intx: seqs=['BEGIN']+seqs+['ROLLBACK' if roll else 'COMMIT']
                ok=True
                for s in seqs:
                    _,_,err=c.fetch(s)
                    if err is not None:
                        errs['ddl '+norm(err)+' '+s[:12]]+=1; ok=False; c.fetch('ROLLBACK') if intx else None; break
                if ok: tabs[t]=(n,'dropped' if roll else final); errs['create']+=1
                elif intx: tabs[t]=(n,'maybe')
            elif m<0.6:
                t=rng.choice(live); n=tabs[t][0]; tabs[t]=(n,'maybe'); roll=rng.random()<0.3
                seqs=['BEGIN',f'DELETE FROM {t} WHERE id = 1',f'DROP TABLE {t}','ROLLBACK'] if roll else [f'DROP TABLE {t}']
                ok=True
                for s in seqs:
                    _,_,err=c.fetch(s)
                    if err is not None: errs['ddl '+norm(err)+' '+s[:12]]+=1; ok=False; c.fetch('ROLLBACK') if roll else None; break
                tabs[t]=(n,'live' if roll or not ok else 'dropped'); errs['drop']+=1
            elif m<0.8:
                t=rng.choice(TB); s=rng.choice((f'CREATE INDEX {t}_x ON {t}(n) COVERING (k)',f'DROP INDEX {t}_x',f'REINDEX INDEX {t}_k',f'PURGE INDEX {t}_u',f'PURGE INDEX {t}_k'))
                _,_,err=c.fetch(s); errs[s[:9]+(' '+norm(err) if err is not None else ' ok')]+=1
            elif int(H.get('alter',1)):
                t=rng.choice(TB); s=rng.choice((f'ALTER TABLE {t} ADD COLUMN zz varchar(16) NULL',f'ALTER TABLE {t} DROP COLUMN zz',f'PURGE DROPPED COLUMNS FROM {t}'))
                if s.startswith('ALTER') : continue_=True
                _,_,err=c.fetch(s); errs[s[:5]+(' '+norm(err) if err is not None else ' ok')]+=1
            time.sleep(rng.choice((0,0.01,0.05)))
    except (OSError,ConnectionError,EOFError) as e: errs['gone '+type(e).__name__]+=1
    except Exception as e:
        import traceback; bad.append(('harness',traceback.format_exc()[-900:]))
    q.put(('d',0,tabs,dict(errs),bad,nxt,None))
# ---- the oracle
def build(base,hist):
    """per table list of (seq, state) lazily: returns function at(t,w,seq)"""
    idx={}
    for w in hist:
        for t in TB:
            idx[t,w]=[(s,ch[t]) for s,ch,a in hist[w] if t in ch]
    return idx
def statesat(base,idx,t,w,s):
    st=dict(base[w][t])
    if s!=0 and base[w][t].get(w*STR,(0,0,-1))[2]==s: return st
    for q_,ch in idx[t,w]:
        for i,x in ch.items():
            if x is None: st.pop(i,None)
            else: st[i]=x
        if q_==s: return st
    return None
def checksnaps(snaps,base,hist,where,rep):
    idx=build(base,hist); n=0; cache={}
    byt={}
    for s,ds in snaps:
        heads={}
        for t,d in ds.items():
            per={}
            for i,r in d.items(): per.setdefault(i//STR,{})[i]=r
            for w in range(1,NW+1):
                got=per.get(w,{}); h=got.get(w*STR)
                if h is None: rep((where,'nohead',s,t,w,len(got))); continue
                hs=h[2]; heads[t,w]=hs
                byt.setdefault((t,w),[]).append((hs,s,got)); n+=1
        if s=='RR' or s=='FINAL':
            for w in range(1,NW+1):
                S=max(heads.get((t,w),0) for t in ds)
                for t in ds:
                    last=max([q_ for q_,ch in idx[t,w] if q_<=S]+[base[w][t][w*STR][2]])
                    if heads.get((t,w))!=last: rep((where,'crosstable',s,t,w,heads.get((t,w)),last,S))
    for (t,w),L in byt.items():
        L.sort(key=lambda x:x[0]); st=dict(base[w][t]); cs=st[w*STR][2]; it=iter(idx[t,w]); 
        for hs,s,got in L:
            while cs!=hs:
                e=next(it,None)
                if e is None: cs=None; break
                for i,x in e[1].items():
                    if x is None: st.pop(i,None)
                    else: st[i]=x
                cs=e[0]
            if cs is None: rep((where,'unknownseq',s,t,w,hs)); break
            if got!=st:
                df=[(i,'exp',st.get(i),'got',got.get(i)) for i in sorted(set(st)|set(got)) if st.get(i)!=got.get(i)]
                rep((where,'state',s,t,w,hs,len(df),df[:3]))
    return n
def main():
    rng=random.Random(seed); t0=time.time(); viol=[]; tot=collections.Counter(); nsnap=0
    def rep(x):
        viol.append(x)
        if len(viol)<=25: print('VIOLATION',str(x)[:1300],flush=True)
    srv=Srv(NAME,PORT,{**dict(cores=2,buffer_pool_frames=512,checkpoint_interval_ms=300,max_wal_size_mb=16,volume_census_at_mount='on'),**conf})
    srv.power=H.get('power','0')!='0'
    def cut(w):
        if srv.power:
            m=rng.choice(('lose','mix','mix','log','log')); st=power_cut(srv,rng,m); tot['cut '+m]+=1; last.append((rnd,w,m,st)); tot['unsynced log']+=st['unsynced_log']; tot['unsynced data']+=st['unsynced_data']
    last=[]
    if not srv.start(): print('no start',srv.tail()); return
    c=srv.c()
    for t in TB:
        for s in (DDL[t].replace('(16) NULL','(16)') if H.get('vidx') else DDL[t],f'CREATE INDEX {t}_k ON {t}(k)',f'CREATE UNIQUE INDEX {t}_u ON {t}(u)')+((f'CREATE INDEX {t}_kc ON {t}(k) COVERING (v, n)',f'CREATE INDEX {t}_v ON {t}(v)',f'CREATE INDEX {t}_kb ON {t}(k, b)') if H.get('vidx') else ()):
            _,tag,err=c.fetch(s)
            if err is not None: print('SETUP',s,err); srv.kill(); return
    state={}; seqs={}
    for w in range(1,NW+1):
        state[w]={t:{} for t in TB}; seqs[w]=1
        for t in TB:
            c.fetch('BEGIN')
            for i in [w*STR]+[w*STR+j for j in rng.sample(range(1,2*NK),NK//2)]:
                r=mk(rng,t,w,1,i,w*STR+(i%STR)); r['k']=r['k'] if i%STR else w*1000+500; state[w][t][i]=r
                _,_,err=c.fetch(f"INSERT INTO {t} VALUES {insval(t,i,r)}")
                if err is not None: print('SETUP',err); srv.kill(); return
            _,_,err=c.fetch('COMMIT')
            if err is not None: print('SETUP',err); srv.kill(); return
    c.close()
    tabs={}; nxt=0; rnd=0; mode=H.get('end','kill'); rs=float(H.get('round',5))
    while time.time()-t0<budget:
        rnd+=1; q=mp.Queue(); dur=rng.uniform(0.3,1)*rs; tend=time.time()+dur+(20 if mode=='kill' else 0)
        base={w:{t:{i:desc(r) for i,r in state[w][t].items()} for t in TB} for w in state}
        ps=[mp.Process(target=worker,args=(w,rng.getrandbits(40),PORT,state[w],seqs[w],tend,q,mode)) for w in state]
        ps+=[mp.Process(target=reader,args=(r,rng.getrandbits(40),PORT,tend,q)) for r in range(int(H.get('readers',2)))]
        if int(H.get('ddl',1)): ps+=[mp.Process(target=ddl,args=(rng.getrandbits(40),PORT,tend,q,tabs,nxt))]
        for p in ps: p.start()
        clean=mode!='kill' or rng.random()<0.15
        if mode=='kill':
            time.sleep(dur)
            if clean: srv.term()
            else: srv.kill()
        res=[q.get(timeout=100) for _ in ps]
        for p in ps: p.join()
        if mode!='kill' and mode!='none': srv.term()
        hist={}; snaps=[]
        for k,w,a,errs,bad,sq,st in res:
            for b in bad: rep((rnd,)+b)
            for e,n in errs.items(): tot[k+' '+e]+=n
            if k=='w': hist[w]=a; seqs[w]=sq
            elif k=='r': snaps+=a
            else: tabs=a; nxt=sq
        nsnap+=checksnaps(snaps,base,hist,rnd,rep)
        if not clean: cut('main')
        if mode!='none':
            if not clean and rng.random()<0.4:
                for _ in range(rng.randrange(1,4)):
                    srv.spawn(); time.sleep(rng.uniform(0.0,0.5)); srv.kill(); tot['recovery kills']+=1; cut('recovery')
            if not srv.start():
                rep((rnd,'MOUNT REFUSED' if srv.p.poll() is not None else 'MOUNT HUNG',srv.tail(900),last[-4:])); break
        c=srv.c()
        ok=True
        fin={}
        for t in TB:
            for s in paths(t)[1:]:
                rows,_,err=c.fetch(s)
                if err is not None: rep((rnd,'readerr',s,str(err))); continue
                bb=[]; d=collect(rows,bb,'FINAL '+s)
                for b in bb: rep((rnd,)+b)
                if t not in fin: fin[t]=d
                elif d!=fin[t]:
                    df=[(i,'scan',fin[t].get(i),'path',d.get(i)) for i in set(d)|set(fin[t]) if d.get(i)!=fin[t].get(i)]
                    rep((rnd,'index-vs-scan',s,len(df),df[:3])); ok=False
        nv=len(viol)
        nsnap+=checksnaps([('FINAL',fin)],base,hist,rnd,rep)
        # durability: head >= last acked; then the state moves to what stands
        idx=build(base,hist)
        for w in state:
            S=max(fin[t][w*STR][2] for t in TB)
            acked=max([s for s,ch,a in hist[w] if a]+[0])
            if S<acked and any(s>S and a for s,ch,a in hist[w]): rep((rnd,'LOST ACKED',w,'stands',S,'acked',acked,last[-3:]))
            if hist[w] and not hist[w][-1][2] and hist[w][-1][0]<=S: tot['in-doubt committed']+=1
        for t,(n,s) in list(tabs.items()):
            rows,_,err=c.fetch(f'SELECT id, k, v FROM {t}')
            for _ in range(20):
                if err is None or 'buffer pool full' not in str(err): break
                tot['m pool-full read asked again']+=1; time.sleep(0.2); rows,_,err=c.fetch(f'SELECT id, k, v FROM {t}')
            if err is not None:
                if s=='live': rep((rnd,'ddl table lost',t,n,str(err)[:200]))
                elif 'orrupt' in str(err): rep((rnd,'ddl table corrupt',t,str(err)[:300]))
                del tabs[t]; continue
            if s=='dropped': rep((rnd,'dropped table back',t,len(rows)))
            good=sorted(int(r[0]) for r in rows)==list(range(1,n+1)) and all(r[2]==gen(t+'/'+r[0],len(r[2])) for r in rows)
            if not good and not (s=='maybe' and not rows): rep((rnd,'ddl table rows',t,s,n,len(rows),[r[0] for r in rows][:40]))
            tabs[t]=(n,'live' if good else 'maybe')
        rows,_,err=c.fetch('SELECT * FROM sys.volume_census')
        if err is None: cen=(c.last_shape and c.last_shape[1],rows)
        if len(viol)>nv+40 or (viol and H.get('stop','1')=='1'): break
        # rebuild full rows
        for w in state:
            for t in TB:
                rows,_,err=c.fetch(f"SELECT {COLS} FROM {t} WHERE id >= {w*STR} AND id < {(w+1)*STR}")
                if err is not None: rep((rnd,'readerr2',t,str(err))); continue
                state[w][t]={int(x[0]):dict(k=int(x[1]),u=int(x[2]),n=int(x[3]),v=x[4],b=x[5],e=[int(float(z)) for z in x[6].strip('[]').split(',')]) for x in rows}
        c.close()
    print('rounds',rnd,'snapshots-per-worker checked',nsnap,'violations',len(viol),'secs',int(time.time()-t0))
    for k,v in sorted(tot.items(),key=lambda x:-x[1])[:int(H.get('top',45))]: print('  ',v,k)
    try: print('census',str(cen)[:1500])
    except NameError: pass
    if srv.p.poll() is None: srv.term()
    sz=sum(os.path.getsize(os.path.join(d,f)) for d,_,fs in os.walk(srv.d) for f in fs); print('dir MB',sz>>20)
    if not viol and H.get('keep','0')=='0': shutil.rmtree(srv.d,ignore_errors=True)
if __name__=='__main__': main()
