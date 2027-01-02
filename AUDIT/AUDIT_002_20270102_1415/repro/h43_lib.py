import os,sys,time,shutil,socket,subprocess,random,zlib,hashlib,struct
W='/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1798804801506-r2'
sys.path.insert(0,W+'/tools')
import kwp
BIN=os.path.expanduser('~/bench-runs/audit-001/')+os.environ.get('KB','build')+'/kds_server'
BASE=os.path.expanduser('~/bench-runs/audit-002/43-reclaim-crash')
class Srv:
    power=False
    def __init__(s,name,port,conf,fresh=True):
        s.d=f'{BASE}/{name}'; s.port=port
        if fresh: shutil.rmtree(s.d,ignore_errors=True)
        os.makedirs(s.d,exist_ok=True)
        c=dict(data_file=s.d+'/kds.db',cores=2,buffer_pool_frames=1024,port=port,log_dir=s.d)
        c.update(conf); s.conf=c
        open(s.d+'/k.conf','w').write(''.join(f'{k} = {v}\n' for k,v in c.items()))
    def spawn(s):
        s.out=open(s.d+'/out.txt','a')
        s.p=subprocess.Popen([BIN,'--config',s.d+'/k.conf'],stdout=s.out,stderr=subprocess.STDOUT,cwd=s.d,env=dict(os.environ,**({} if os.environ.get('REALSYNC') else ({'LD_PRELOAD':BASE+'/power.so','KDS_JOURNAL':s.d+'/journal'} if s.power else {'LD_PRELOAD':BASE+'/nosync.so'}))))
    def wait(s,t=60):
        e=time.time()+t
        while time.time()<e:
            if s.p.poll() is not None: return False
            try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); return True
            except OSError: time.sleep(0.03)
        return False
    def start(s):
        s.spawn(); return s.wait()
    def c(s,t=40): return kwp.Connection('127.0.0.1',s.port,timeout=t)
    def kill(s): s.p.kill(); s.p.wait()
    def term(s): s.p.terminate(); s.p.wait(60)
    def tail(s,n=1500):
        try: return open(s.d+'/out.txt').read()[-n:]
        except Exception as e: return repr(e)
COLS='id,k,u,n,v,b,e'
DDL={
 'tb':"CREATE TABLE tb (id int64 PRIMARY KEY, k int64, u int64, n int64, v varchar(16) NULL, b bytea(16) NULL, e vector(24)) BTREE SPARE 4",
 'th':"CREATE TABLE th (id int64 PRIMARY KEY, k int64, u int64, n int64, v varchar(16) NULL, b bytea(16) NULL, e vector(24)) HEAP SPARE 4",
 'tk':"CREATE TABLE tk (c varchar(16), id int64, k int64, u int64, n int64, v varchar(16) NULL, b bytea(16) NULL, e vector(24), PRIMARY KEY (c, id)) HEAP SPARE 4",
 'te':"CREATE TABLE te (g int64, id int64, k int64, u int64, n int64, v varchar(16) NULL, b bytea(16) NULL, e vector(24), PRIMARY KEY (g BITS 12, id BITS 40)) BTREE SPARE 4",
}
TABLES=list(DDL)
def keypred(t,i):
    if t=='tk': return f"c = 'c{i%7}-longer-than-16' AND id = {i}"
    if t=='te': return f"g = {i%5} AND id = {i}"
    return f"id = {i}"
def insval(t,i,r):
    pre={'tk':f"'c{i%7}-longer-than-16', ",'te':f"{i%5}, "}.get(t,'')
    return f"({pre}{i}, {r['k']}, {r['u']}, {r['n']}, {lit(r['v'])}, {litb(r['b'])}, {litv(r['e'])})"
def lit(v): return 'NULL' if v is None else "'"+v+"'"
def litb(v): return 'NULL' if v is None else "'"+v+"'"
def litv(e): return "'["+','.join(map(str,e))+"]'"
def gen(tag,L):
    h=hashlib.md5(tag.encode()).hexdigest(); s=tag+'|'+str(L)+'|'+h
    return (s*(L//len(s)+1))[:L]
def crc(v): return None if v is None else (len(v),zlib.crc32(v.encode()),v[:28])
def desc(r): return (r['k'],r['u'],r['n'],crc(r['v']),crc(r['b']),tuple(r['e'][:4]))
def rowdesc(x):
    e=x[6].strip('[]').split(','); e=[int(float(z)) for z in e]
    if any(z!=e[3] for z in e[4:]): e=['BADVEC']+e
    return int(x[0]),(int(x[1]),int(x[2]),int(x[3]),crc(x[4]),crc(x[5]),tuple(e[:4]))
_rf=kwp.renderer_for
def _vec(raw): return '['+','.join(str(x) for x in struct.unpack('<%df'%(len(raw)//4),raw))+']'
kwp.renderer_for=lambda f: _vec if f['name']=='e' else _rf(f)
def _rv(field,raw): return None if raw is None else kwp.renderer_for(field)(raw)
kwp.render_value=_rv
ALL=[]
_sp=Srv.spawn
def _spawn(s): _sp(s); ALL.append(s.p)
Srv.spawn=_spawn
import atexit
def _reap():
    if os.getpid()==_me:
        for p in ALL:
            if p.poll() is None: p.kill()
_me=os.getpid(); atexit.register(_reap)
# ---- a power cut after the kill (power.c)
def power_cut(srv,rng,mode):
    """mode 'lose': every unsynced write is lost; 'mix': each 4 KiB log block and each 8 KiB data page keeps any version
    since its last sync; 'log': data writes all kept, the log cut at a random unsynced write (prefix kept)."""
    j=srv.d+'/journal'; import mmap as mm
    if os.path.getsize(j)<8: return dict(writes=0,unsynced_log=0,unsynced_data=0,undone=0)  # killed before its first write
    f=open(j,'rb'); m=mm.mmap(f.fileno(),0,access=mm.ACCESS_READ); end=struct.unpack_from('<Q',m,0)[0]; at=8
    w=[]; syn={}
    while at<end:
        k,fl,ino,off,ln,sq=struct.unpack_from('<IIQQQQ',m,at); at+=40
        if k==1:
            w.append((ino,off,ln,sq,None if fl else at)); at+=0 if fl else (ln+7)//8*8
        else: syn[ino]=max(syn.get(ino,0),sq)
    names={}
    for d,_,fs in os.walk(srv.d):
        for n in fs:
            p=os.path.join(d,n); names[os.stat(p).st_ino]=p
    un=[x for x in w if x[3]>syn.get(x[0],0) and x[0] in names and not names[x[0]].endswith('.tmp')]
    st={'writes':len(w),'unsynced_log':0,'unsynced_data':0,'undone':0}
    ver={}
    for ino,off,ln,sq,o in un:
        log='wal' in os.path.basename(names[ino]); st['unsynced_log' if log else 'unsynced_data']+=1
        g=4096 if log else 8192
        b=off//g
        while b*g<off+ln: ver.setdefault((ino,b,g,log),[]).append((ino,off,ln,sq,o)); b+=1
    logs=sorted(x[3] for x in un if 'wal' in os.path.basename(names[x[0]]))
    cut=rng.choice(logs+[logs[-1]+1]) if logs else 0
    fds={}; part=next((x for x in un if x[3]==cut),None) if mode=='log' else None; sect=rng.randrange(0,part[2]//512+1)*512 if part else 0
    for (ino,b,g,log),ws in ver.items():
        if mode=='lose': keep=0
        elif mode=='log': keep=len(ws) if not log else sum(1 for x in ws if x[3]<cut)
        else: keep=rng.randrange(len(ws)+1)
        if keep==len(ws): continue
        st['undone']+=1
        fd=fds.setdefault(ino,None) or os.open(names[ino],os.O_RDWR); fds[ino]=fd
        for i_,off,ln,sq,o in reversed(ws[keep:]):
            a=max(off,b*g); z=min(off+ln,b*g+g)
            if log and sq==cut: a=max(a,(off+sect)//512*512)  # the cut write keeps its first sectors
            if a>=z: continue
            os.pwrite(fd,bytes(z-a) if o is None else m[o+a-off:o+z-off],a)
    for fd in fds.values(): os.close(fd)
    m.close(); f.close(); return st
