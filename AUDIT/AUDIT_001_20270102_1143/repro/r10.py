from srv import *
import threading
s=Srv('r10',cores=2,port=26080)
try:
    a=s.c(); q(a,"CREATE TABLE a (id int64 PRIMARY KEY, x int64, n int64)",True); q(a,"CREATE TABLE b (id int64 PRIMARY KEY, y int64)",True); q(a,"CREATE TABLE w (id int64 PRIMARY KEY, n int64)",True); q(a,"INSERT INTO w VALUES (1,1)",True)
    q(a,"INSERT INTO a VALUES "+",".join(f"({i+1},10,0)" for i in range(60)),True)
    for h in range(100): q(a,"INSERT INTO b VALUES "+",".join(f"({h*1000+i+1},0)" for i in range(1000)),True)
    def phase(writer,join):
        stop=[False]; lat={}
        rs=[s.c() for _ in range(6)]; ws=[s.c() for _ in range(2)]; js=s.c(); out=[]
        def loop(c,sql,k):
            lat[k]=[]
            while not stop[0]:
                t=time.time(); q(c,sql,True); lat[k].append(time.time()-t); time.sleep(0.002)
        th=[threading.Thread(target=loop,args=(c,"SELECT n FROM w WHERE id = 1",f'R{i}')) for i,c in enumerate(rs)]
        if writer: th+=[threading.Thread(target=loop,args=(c,f"UPDATE a SET n = n + 1 WHERE id = {i+1}",f'W{i}')) for i,c in enumerate(ws)]
        [t.start() for t in th]; time.sleep(0.2); t0=time.time()
        if join: out=q(js,"SELECT COUNT(*) FROM a WHERE EXISTS (SELECT b.id FROM b WHERE b.y > a.x)",True)
        else: time.sleep(1.5)
        el=time.time()-t0; stop[0]=True; [t.join() for t in th]
        print(f'writer={writer} join={join} window={el:.2f}s',out,{k:'%.0fms'%(max(v)*1e3) for k,v in sorted(lat.items()) if v})
    phase(True,False); phase(False,True); phase(True,True)
finally: s.stop()
