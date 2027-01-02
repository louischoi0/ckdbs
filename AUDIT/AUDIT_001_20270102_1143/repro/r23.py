import sys; from srv import *
import srv
BIN=sys.argv[1]; port=int(sys.argv[2])
def start(name):
    s=Srv.__new__(Srv); s.d=f'{B}/run/{name}'; s.port=port; shutil.rmtree(s.d,ignore_errors=True); os.makedirs(s.d)
    open(s.d+'/k.conf','w').write(f'data_file = {s.d}/kds.db\ncores = 1\nbuffer_pool_frames = 16384\nport = {port}\nlog_dir = {s.d}\n')
    s.p=subprocess.Popen([f'{B}/{BIN}/kds_server','--config',s.d+'/k.conf'],stdout=open(s.d+'/out.txt','a'),stderr=subprocess.STDOUT,cwd=s.d)
    for _ in range(100):
        try: socket.create_connection(('127.0.0.1',port),0.2).close(); return s
        except OSError: time.sleep(0.1)
    raise SystemExit('no start')
def nest(n): return "SELECT a FROM t WHERE "+"a=NOW()-(SELECT a FROM t WHERE "*n+"a=1"+")"*n
def union(n): return "SELECT 1"+" UNION ALL SELECT 1"*n
for label,f,ns in (('nested subquery in a function operand',nest,(10,200,600,2000)),('UNION ALL chain',union,(100,2000,9000,20000))):
    s=start('r23_'+str(port)); 
    for n in ns:
        sql=f(n); 
        try: c=s.c(); r=q(c,sql,True)
        except Exception as e: r='EXC '+repr(e)
        time.sleep(0.3); rc=s.p.poll()
        print(f'{BIN}: {label} n={n} bytes={len(sql)} reply={r[:90]!r} server={"alive" if rc is None else "DIED rc=%s"%rc}',flush=True)
        if rc is not None: break
    if s.p.poll() is None: s.kill()
