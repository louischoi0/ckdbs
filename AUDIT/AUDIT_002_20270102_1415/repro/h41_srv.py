import atexit,resource,subprocess,sys,os,time,shutil,socket
W='/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1798804801506-r2'
sys.path.insert(0,W+'/tools')
import kwp
B=os.path.expanduser('~/bench-runs/audit-001')
D=os.path.expanduser('~/bench-runs/audit-002/41-differential')
CAP=int(os.environ.get('CAPG','2'))<<30  # address space a server may take: without it one layer join took 13.7 GB and the host's OOM killer ran
class Srv:
    def __init__(s,name,cores=1,port=27100,extra=''):
        s.d=f'{D}/{name}'; s.port=port
        shutil.rmtree(s.d,ignore_errors=True); os.makedirs(s.d)
        open(s.d+'/k.conf','w').write(f'data_file = {s.d}/kds.db\ncores = {cores}\n{'' if 'buffer_pool_frames' in extra else 'buffer_pool_frames = 16384'}\nport = {port}\nlog_dir = {s.d}\ndurability = {os.environ.get("DUR","relaxed")}\n{extra}\n')
        s.start()
    def start(s):
        s.p=subprocess.Popen([B+'/'+os.environ.get('KB','build-rel')+'/kds_server','--config',s.d+'/k.conf'],stdout=open(s.d+'/out.txt','a'),stderr=subprocess.STDOUT,cwd=s.d,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_AS,(CAP,CAP))); atexit.register(s.p.kill)
        for _ in range(1200):
            try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); return
            except OSError: time.sleep(0.1)
            if s.p.poll() is not None: raise SystemExit('server died: '+open(s.d+'/out.txt').read()[-1500:])
    def c(s,**k):
        for _ in range(50):
            try: return kwp.Connection('127.0.0.1',s.port,timeout=60,**k)
            except OSError: time.sleep(0.3)
        raise SystemExit('no connection')
    def stop(s):
        s.p.terminate()
        try: s.p.wait(30)
        except Exception: s.p.kill(); s.p.wait()
    def kill(s): s.p.kill(); s.p.wait()
    def clean(s): shutil.rmtree(s.d,ignore_errors=True)
