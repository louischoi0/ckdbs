"""Harness of hunter 42-concurrency: a server, threads in forked processes, a checker log."""
import atexit,signal,subprocess,sys,os,time,shutil,socket,random,threading,multiprocessing as mp,traceback,json,collections
W=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../..'))
sys.path.insert(0,W+'/tools')
import kwp
BIN=os.path.expanduser('~/bench-runs/audit-001')
B=os.path.expanduser('~/bench-runs/audit-002/42-concurrency')
class Srv:
    def __init__(s,name,cores=1,port=27200,extra='',kb=None,frames=16384):
        s.d=f'{B}/{name}'; s.port=port; s.kb=kb or os.environ.get('KB','build-rel')
        shutil.rmtree(s.d,ignore_errors=True); os.makedirs(s.d)
        open(s.d+'/k.conf','w').write(f'data_file = {s.d}/kds.db\ncores = {cores}\nbuffer_pool_frames = {frames}\nport = {port}\nlog_dir = {s.d}\n{extra}\n')
        s.start()
    def start(s):
        for _ in range(300):   # an earlier script's server may still be stopping on this port
            try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); time.sleep(0.2)
            except OSError: break
        else: raise SystemExit('port busy')
        s.p=subprocess.Popen([f'{BIN}/{s.kb}/kds_server','--config',s.d+'/k.conf'],stdout=open(s.d+'/out.txt','a'),stderr=subprocess.STDOUT,cwd=s.d,env=dict(os.environ,**({'LD_PRELOAD':B+'/syncshim.so'} if os.environ.get('SHIM') else {})))
        atexit.register(lambda p=s.p,me=os.getpid(): p.poll() is None and os.getpid()==me and p.terminate())
        for _ in range(1200):
            try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); return
            except OSError: time.sleep(0.1)
            if s.p.poll() is not None: raise SystemExit('server died: '+open(s.d+'/out.txt').read()[-1500:])
    def c(s,t=60): return C(s.port,t)
    def stop(s):
        rc=s.p.poll()
        if rc is not None: print('!! SERVER DIED rc',rc,open(s.d+'/out.txt').read()[-1500:]); return
        s.p.terminate(); s.p.wait(240); shutil.rmtree(s.d,ignore_errors=True)
signal.signal(signal.SIGTERM,lambda *a: sys.exit(1))
class E(Exception): pass
class C:
    def __init__(s,port,t=60): s.k=kwp.Connection('127.0.0.1',port,timeout=t)
    def q(s,sql):
        rows,tag,err=s.k.fetch(sql)
        if err: raise E(str(err))
        s.tag=tag
        return [[None if v is None else int(v) if v.lstrip('-').isdigit() else v for v in r] for r in rows]
    def try_(s,sql):
        try: return s.q(sql)
        except E as e: return 'ERR '+str(e)[:300]
    def prep(s,n,sql):
        try: s.k.prepare(n,sql)
        except kwp.KwpError as e: raise E(str(e))
    def x(s,n,*a):
        """prepared, int64 params, returns raw little-endian ints"""
        try: f,rows,tag,aff=s.k.execute_prepared(n,[kwp.Connection.int64(v) for v in a])
        except kwp.KwpError as e: raise E(str(e))
        s.tag=tag; s.aff=aff
        return [[None if v is None else int.from_bytes(v,'little',signed=True) for v in r] for r in rows]
    def rb(s):
        try: s.q('ROLLBACK')
        except E: pass
def run(port,secs,groups,seed=1):
    """groups: list (one process each) of lists of fn(conn,rng,stat,log,stop,idx). Returns (Counter, log lines)."""
    t_end=time.time()+secs; M=mp.get_context('fork'); q=M.Queue()
    def proc(gi,fns):
        st=collections.Counter(); logs=[]; errs=collections.Counter()
        def th(fi,fn):
            rng=random.Random(seed*1000+gi*100+fi)
            try: fn(C(port),rng,st,logs.append,lambda: time.time()>t_end,gi*100+fi)
            except Exception as e: logs.append('THREAD '+fn.__name__+' '+traceback.format_exc()[-700:])
        ts=[threading.Thread(target=th,args=(i,f)) for i,f in enumerate(fns)]
        [t.start() for t in ts]; [t.join() for t in ts]
        q.put((dict(st),logs[:60],len(logs)))
    ps=[M.Process(target=proc,args=(i,g)) for i,g in enumerate(groups)]
    [p.start() for p in ps]
    tot=collections.Counter(); logs=[]; n=0
    for _ in ps:
        a,b,c=q.get(timeout=secs+120); tot.update(a); logs+=b; n+=c
    [p.join() for p in ps]
    return tot,logs,n
def short(e):
    import re
    return re.sub(r'\d+','#',str(e))[:110]
