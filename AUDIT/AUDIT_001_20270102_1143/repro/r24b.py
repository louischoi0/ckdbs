from srv import *
import threading
s=Srv('r24b',cores=4,port=26071)
try:
    a=s.c(); q(a,"CREATE TABLE t (id int64 PRIMARY KEY, c int64 CABIN, pad varchar(200))",True); q(a,"CREATE TABLE o (id int64 PRIMARY KEY, x int64)",True)
    for h in range(200): q(a,"INSERT INTO t VALUES "+",".join(f"({h*1000+i+1},{1000+i},'{'p'*150}')" for i in range(1000)),True)
    t0=time.time(); q(a,"SELECT id FROM t WHERE c = 999",True); print('walk ms',round((time.time()-t0)*1e3,1))
    w=s.c(); ins=s.c(); dr=s.c(); ss=[s.c() for _ in range(4)]; bad=n=0; t0=time.time(); nid=10**7
    while time.time()-t0<40 and bad<3:
        n+=1; K=10**6+n; J=2*10**6+n; nid+=1; q(a,"DELETE FROM o",True); q(a,f"INSERT INTO o VALUES ({2*n},{J}),({2*n+1},{K})",True)
        sql="SELECT o.id, t.id FROM o JOIN t ON t.c = o.x"; out={}
        if n==1: q(a,"EXPLAIN "+sql)
        th=[threading.Thread(target=lambda:out.update(w=q(w,f"SELECT id FROM t WHERE c = {K}",True)))]; th[0].start(); time.sleep(0.003)
        i=q(ins,f"INSERT INTO t VALUES ({nid},{K},'x')",True)
        for j,c in enumerate(ss): x=threading.Thread(target=lambda j=j,c=c:out.__setitem__(j,q(c,sql,True))); x.start(); th.append(x)
        time.sleep(0.003); d=q(dr,"DROP CABIN ON t(c)",True); early='w' in out; [x.join() for x in th]
        miss=[j for j in range(4) if str(nid) not in out[j]]
        if miss: bad+=1; print('round',n,'insert committed before S:',i[:40],'| S missing row in',miss,out[miss[0]],'| plain now:',q(a,f"SELECT id FROM t WHERE c = {K}",True))
        q(a,"CREATE CABIN ON t(c)",True)
    print('rounds',n,'bad',bad,'last W finished before drop:',early,d[:50],out)
finally: s.stop()
