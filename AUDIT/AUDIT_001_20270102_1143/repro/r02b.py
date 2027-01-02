from srv import *
import threading
s=Srv('r02b',cores=2,port=25994,extra='lock_wait_fault_net_ms = 20000')
try:
    a=s.c()
    q(a,"CREATE TABLE p (id int64 PRIMARY KEY, v int64)"); q(a,"CREATE TABLE z (id int64 PRIMARY KEY, w int64)")
    for h in range(4): q(a,"INSERT INTO p VALUES "+",".join(f"({h*1000+i+1},{h*1000+i+1})" for i in range(1000)),True)
    q(a,"INSERT INTO z VALUES "+",".join(f"({i+1},{3990 if i==0 else 1000000+i})" for i in range(400)),True)
    b=s.c(); q(b,"BEGIN"); q(b,"UPDATE p SET v = 1 WHERE id = 1")
    res=[]
    def dl():
        t=time.time(); res.append(q(b,"DELETE FROM p WHERE v IN (SELECT w FROM z)")); print('delete took',round(time.time()-t,2))
    conns=[s.c() for _ in range(4)]
    th=threading.Thread(target=dl); th.start(); time.sleep(0.3)
    def mk(i,c):
        t=time.time(); r1=q(c,f"CREATE TABLE c{i} (id int64 PRIMARY KEY, pid int64 REFERENCES p)",True); r2=q(c,f"INSERT INTO c{i} VALUES (1,3990)",True)
        print('child',i,round(time.time()-t,2),'s delete_done=',bool(res),r1[:60],'|',r2[:80])
    ts=[threading.Thread(target=mk,args=x) for x in enumerate(conns)]
    [t.start() for t in ts]; [t.join() for t in ts]; th.join(); q(b,"COMMIT")
    q(a,"SELECT * FROM p WHERE id = 3990")
    for i in range(4): q(a,f"SELECT * FROM c{i}")
finally: s.stop()
