from srv import *
import threading
s=Srv('r31b',cores=4,port=26054,extra='lock_wait_fault_net_ms = 4000')
try:
    a=s.c()
    for x in ["CREATE TABLE z (id int64 PRIMARY KEY, w int64)","CREATE TABLE o (id int64 PRIMARY KEY, v int64)"]: q(a,x,True)
    for h in range(3): q(a,"INSERT INTO o VALUES "+",".join(f"({h*1000+i+1},{h*1000+i+1})" for i in range(1000)),True)
    q(a,"INSERT INTO z VALUES "+",".join(f"({i+1},{5000000+i})" for i in range(700)),True)
    st={}; t0=time.time(); n=0
    while time.time()-t0<35:
        n+=1; q(a,f"CREATE TABLE p{n} (id int64 PRIMARY KEY, v int64)",True); q(a,f"INSERT INTO p{n} VALUES (1,0),(7,0)",True)
        q(a,f"CREATE TEMPLATE tb{n} (x int64) AS UPDATE p{n} SET v = 1 WHERE id = 1; UPDATE o SET v = v WHERE v IN (SELECT w FROM z); DELETE FROM p{n} WHERE id = $x; END",True)
        c=[s.c() for _ in range(3)]; out=[]
        th=threading.Thread(target=lambda:out.append(q(c[0],f"CALL tb{n}(7)",True))); th.start(); time.sleep(0.012)
        q(c[1],f"CREATE TABLE ch{n} (id int64 PRIMARY KEY, pid int64 REFERENCES p{n})",True); i=q(c[2],f"INSERT INTO ch{n} VALUES (1,7)",True); th.join()
        p=q(a,f"SELECT id FROM p{n} WHERE id = 7",True); ch=q(a,f"SELECT pid FROM ch{n}",True)
        k=('DANGLING' if "'7'" not in p and "'7'" in ch else 'consistent', out[0].split(' rows=[')[0][:60].replace(f'tb{n}','tb')); st[k]=st.get(k,0)+1
        if k[0]=='DANGLING' and st[k]==1: print('round',n,out[0],'| child insert:',i[:30],'| parent 7:',p,'| child:',ch)
        for x in c: x.close()
    print('rounds',n,st)
finally: s.stop()
