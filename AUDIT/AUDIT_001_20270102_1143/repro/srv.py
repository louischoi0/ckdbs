import subprocess,sys,os,time,shutil,socket
W='/home/ukjin/workspaces/ckdbs/.claude/worktrees/audit-whole-engine'
sys.path.insert(0,W+'/tools')
import kwp
B=os.path.expanduser('~/bench-runs/audit-001')
class Srv:
    def __init__(s,name,cores=1,port=25991,extra='',fresh=True):
        s.d=f'{B}/run/{name}'; s.port=port
        if fresh: shutil.rmtree(s.d,ignore_errors=True)
        os.makedirs(s.d,exist_ok=True)
        open(s.d+'/k.conf','w').write(f'data_file = {s.d}/kds.db\ncores = {cores}\nbuffer_pool_frames = 16384\nport = {port}\nlog_dir = {s.d}\n{extra}\n')
        s.start()
    def start(s):
        s.p=subprocess.Popen([B+'/'+os.environ.get('KB','build')+'/kds_server','--config',s.d+'/k.conf'],stdout=open(s.d+'/out.txt','a'),stderr=subprocess.STDOUT,cwd=s.d)
        for _ in range(100):
            try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); return
            except OSError: time.sleep(0.1)
            if s.p.poll() is not None: raise SystemExit('server died: '+open(s.d+'/out.txt').read()[-1500:])
    def c(s,**k): return kwp.Connection('127.0.0.1',s.port,timeout=20,**k)
    def stop(s): s.p.terminate(); s.p.wait(30)
    def kill(s): s.p.kill(); s.p.wait()
def q(c,sql,quiet=False):
    try:
        rows,tag,err=c.fetch(sql); r=('ERR '+str(err)) if err else f'{tag} rows={rows}'
    except Exception as e: r='EXC '+repr(e)
    if not quiet: print('>',sql[:200],'\n    ',r[:600])
    return r
