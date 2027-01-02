from srv import *
import threading
s=Srv('rH2',port=25999,extra='lock_wait_fault_net_ms = 10000')
try:
    for stmt in ("DELETE FROM t WHERE v IN (SELECT w FROM z)","UPDATE t SET tag = 1 WHERE v IN (SELECT w FROM z)","SELECT id, v FROM t WHERE v IN (SELECT w FROM z) FOR UPDATE","DELETE FROM t WHERE v = 5"):
        a,b=s.c(),s.c()
        for x in ["DROP TABLE t","DROP TABLE z","CREATE TABLE t (id int64 PRIMARY KEY, v int64, tag int64)","CREATE TABLE z (id int64 PRIMARY KEY, w int64)","INSERT INTO t VALUES (1,5,0),(7,9,0),(8,9,0)","INSERT INTO z VALUES (1,5)","BEGIN","UPDATE t SET v = 5 WHERE id = 7"]: q(a,x,True)
        print('\n--- committed rows (1,5,0),(7,9,0),(8,9,0): only id 1 has v=5')
        if 'FOR UPDATE' in stmt: q(b,"BEGIN",True)
        th=threading.Thread(target=lambda:q(b,stmt)); th.start(); time.sleep(0.5); q(a,"ROLLBACK",True); th.join()
        if 'FOR UPDATE' in stmt: q(b,"ROLLBACK",True)
        q(a,"SELECT * FROM t")
finally: s.stop()
