from srv import *
import threading
s=Srv('r31c',cores=4,port=26052,extra='lock_wait_fault_net_ms = 4000')
try:
    a=s.c()
    for x in ["CREATE TABLE w (id int64 PRIMARY KEY, n int64)","INSERT INTO w VALUES (1,0)","CREATE TABLE z (id int64 PRIMARY KEY, w int64)","CREATE TABLE o (id int64 PRIMARY KEY, v int64)","CREATE TABLE t (id int64 PRIMARY KEY, k int64, tag int64)","CREATE INDEX ix ON t (k)"]: q(a,x,True)
    for h in range(20): q(a,"INSERT INTO t VALUES "+",".join(f"({h*1000+i+1},{h*1000+i+1},0)" for i in range(1000)),True)
    for h in range(3): q(a,"INSERT INTO o VALUES "+",".join(f"({h*1000+i+1},{h*1000+i+1})" for i in range(1000)),True)
    q(a,"INSERT INTO z VALUES "+",".join(f"({i+1},{5000000+i})" for i in range(700)),True)
    q(a,"CREATE TEMPLATE ta (x int64) AS UPDATE w SET n = n + 1 WHERE id = 1; UPDATE o SET v = v WHERE v IN (SELECT w FROM z); UPDATE t SET tag = 1 WHERE k = $x; END"); q(a,"CALL ta(100)")
    bad=n=0; t0=time.time(); stats={}
    while time.time()-t0<22 and bad<3:
        n+=1; K=10**6+n; c=[s.c() for _ in range(3)]; out=[]
        tt=time.time(); th=threading.Thread(target=lambda:(q(c[0],"SELECT n FROM w WHERE id = 1",True),out.append(q(c[0],f"CALL ta({K})",True)))); th.start(); time.sleep(0.01)
        r=q(c[1],"REINDEX INDEX ix",True); i=q(c[2],f"INSERT INTO t VALUES ({K},{K},0)",True); early=bool(out); ti=time.time()-tt; th.join(); tc=time.time()-tt
        g=q(a,f"SELECT tag FROM t WHERE id = {K}",True); gap=(tc-ti)*1e3; key=('gap>25ms' if gap>25 else 'gap<=25ms',out[0].split('rows=')[1].strip(),'tag='+g.split("'")[1] if "'" in g else g); stats[key]=stats.get(key,0)+1
        for x in c: x.close()
    print('rounds',n,stats)
finally: s.stop()
