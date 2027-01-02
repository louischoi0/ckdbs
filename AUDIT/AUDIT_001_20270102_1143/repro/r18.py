from srv import *
import threading
def one(i,kind,delay):
    s=Srv(f'r18_{i}',port=26000+i,extra='txn_lifetime_ceiling_ms = 600000')
    c=s.c(); c2=s.c(); q(c,f"CREATE TABLE t (id int64 PRIMARY KEY, a int64) {kind}",True); q(c,"CREATE TABLE w (id int64 PRIMARY KEY, a int64)",True); q(c,"INSERT INTO t VALUES (1000000,1)",True)
    q(c,"BEGIN",True)
    for b in range(30): r=q(c,"INSERT INTO t VALUES "+",".join(f"({b*1000+j+1},{j})" for j in range(1000)),True)
    r1=q(c,"INSERT INTO t VALUES (500000,1)",True); r2=q(c,"UPDATE t SET a = 2 WHERE id = 500000",True)
    t0=time.time(); done=[]
    def rb(): q(c,"ROLLBACK",True); done.append(time.time()-t0)
    th=threading.Thread(target=rb); th.start(); time.sleep(delay)
    alive=not done; s.kill(); th.join()
    s.p=subprocess.Popen([B+'/'+os.environ.get('KB','build')+'/kds_server','--config',s.d+'/k.conf'],stdout=open(s.d+'/out2.txt','w'),stderr=subprocess.STDOUT,cwd=s.d)
    for _ in range(60):
        time.sleep(0.2)
        if s.p.poll() is not None: break
        try: socket.create_connection(('127.0.0.1',s.port),0.2).close(); break
        except OSError: pass
    rc=s.p.poll(); m='MOUNTED' if rc is None else 'REFUSED rc=%s '%rc+open(s.d+'/out2.txt').read()[-420:]
    if rc is None: s.stop()
    return f'{kind} delay={delay} rollback_running_at_kill={alive} {r1[:30]} {r2[:30]} -> {m}'
from concurrent.futures import ThreadPoolExecutor
jobs=[(i,k,d) for i,(k,d) in enumerate([(k,d) for k in ('HEAP','BTREE') for d in (0.01,0.03,0.08,0.2)])]
with ThreadPoolExecutor(4) as e:
    for r in e.map(lambda a:one(*a),jobs): print(r)
