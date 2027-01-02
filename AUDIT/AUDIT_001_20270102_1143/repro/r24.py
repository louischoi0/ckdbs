from srv import *
import threading
s=Srv('r24',cores=4,port=26070)
try:
    a=s.c(); q(a,"CREATE TABLE t (id int64 PRIMARY KEY, c int64 CABIN, pad varchar(200))"); q(a,"CREATE TABLE o (id int64 PRIMARY KEY, x int64)"); q(a,"INSERT INTO o VALUES (1,5)")
    for h in range(60): q(a,"INSERT INTO t VALUES "+",".join(f"({h*1000+i+1},{1000+i},'{'p'*150}')" for i in range(1000)),True)
    t0=time.time(); q(a,"SELECT COUNT(*) FROM t WHERE c = 999"); print('walk s',time.time()-t0)
    cs=[s.c() for _ in range(6)]; bad=0; n=0; t0=time.time(); nid=1000000
    while time.time()-t0<40 and bad<3:
        n+=1; K=100000+n; out=[]
        w=threading.Thread(target=lambda:out.append(q(cs[0],f"SELECT id FROM t WHERE c = {K}",True))); w.start()
        time.sleep(0.004); nid+=1; r1=q(cs[1],f"INSERT INTO t VALUES ({nid},{K},'x')",True); r2=q(cs[2],"DROP CABIN ON t(c)",True); w.join()
        q(a,"CREATE CABIN ON t(c)",True)
        r=q(cs[3],f"SELECT id FROM t WHERE c = {K}",True)
        if str(nid) not in r: bad+=1; print('MISSING after re-create',K,r,out)
    print('rounds',n,'bad',bad,r1[:50],r2[:60])
finally: s.stop()
