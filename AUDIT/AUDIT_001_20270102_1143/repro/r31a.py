from srv import *
import threading
s=Srv('r31a',cores=2,port=26051,extra='lock_wait_fault_net_ms = 4000')
def bg(call_c,sql,out):
    t=time.time(); out.append((q(call_c,sql,True),round(time.time()-t,2)))
try:
    a=s.c()
    for x in ["CREATE TABLE w (id int64 PRIMARY KEY, n int64)","INSERT INTO w VALUES (1,0)","CREATE TABLE z (id int64 PRIMARY KEY, w int64)","CREATE TABLE o (id int64 PRIMARY KEY, v int64)",
      "CREATE TABLE t (id int64 PRIMARY KEY, k int64, tag int64)","INSERT INTO t VALUES (1,100,0)","CREATE INDEX ix ON t (k)","CREATE TABLE p (id int64 PRIMARY KEY, v int64)","INSERT INTO p VALUES (1,0),(7,0)"]: q(a,x,True)
    for h in range(3): q(a,"INSERT INTO o VALUES "+",".join(f"({h*1000+i+1},{h*1000+i+1})" for i in range(1000)),True)
    q(a,"INSERT INTO z VALUES "+",".join(f"({i+1},{5000000+i})" for i in range(400)),True)
    slow="UPDATE o SET v = v WHERE v IN (SELECT w FROM z)"
    for h in range(5): q(a,"INSERT INTO t VALUES "+",".join(f"({10000+h*1000+i},{10000+h*1000+i},0)" for i in range(1000)),True)
    q(a,"EXPLAIN UPDATE t SET tag = 1 WHERE k = 777")
    q(a,f"CREATE TEMPLATE ta (x int64) AS UPDATE w SET n = n + 1 WHERE id = 1; {slow}; UPDATE t SET tag = 1 WHERE k = $x; END")
    q(a,f"CREATE TEMPLATE tb (x int64) AS UPDATE p SET v = 1 WHERE id = 1; {slow}; DELETE FROM p WHERE id = $x; END")
    q(a,"CALL ta(100)"); 
    def race(call,fns,label):
        print('\n---',label)
        others=[s.c() for _ in range(4)]; cc=s.c(); out=[]
        th=threading.Thread(target=bg,args=(cc,call,out)); th.start(); time.sleep(0.15)
        hit=[]
        def f(i,c):
            for sql in fns:
                t=time.time(); r=q(c,sql.replace('#',str(i)),True); hit.append((i,sql.replace('#',str(i))[:60],r[:90],'call_done='+str(bool(out)),round(time.time()-t,2)))
        ts=[threading.Thread(target=f,args=x) for x in enumerate(others)]; [x.start() for x in ts]; [x.join() for x in ts]; th.join()
        for h in hit: print('  ',h)
        print('  CALL ->',out)
    race("CALL ta(777)",["REINDEX INDEX ix","INSERT INTO t VALUES (70#,777,0)"],'A: REINDEX + insert committed mid-call; the later body UPDATE should update the rows committed before it')
    q(a,"SELECT * FROM t WHERE k = 777")
finally: s.stop()
