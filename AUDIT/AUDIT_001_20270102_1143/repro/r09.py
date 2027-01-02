from srv import *
s=Srv('r09')
try:
    c=s.c()
    for x in ["CREATE TABLE a (id int64 PRIMARY KEY, bid int64, x int64)","CREATE TABLE b (id int64 PRIMARY KEY, y int64)","CREATE TABLE cc (id int64 PRIMARY KEY, k int64, x int64)","CREATE TABLE d (id int64 PRIMARY KEY)","CREATE TABLE t (id int64 PRIMARY KEY, a int64, z int64)",
     "INSERT INTO a VALUES (1,10,7)","INSERT INTO b VALUES (10,7)","INSERT INTO cc VALUES (1,1,5)","INSERT INTO d VALUES (1)","INSERT INTO t VALUES (1,0,9)","INSERT INTO t VALUES (2,0,5)","INSERT INTO t VALUES (3,0,9)"]: q(c,x)
    print("--- (a) expect 1 row id=1")
    q(c,"SELECT a.id FROM a JOIN b ON a.bid = b.id WHERE a.x IN (SELECT b.y FROM cc WHERE cc.k = 1)")
    q(c,"SELECT a.id FROM a JOIN b ON a.bid = b.id WHERE a.x = b.y")
    print("--- (b) expect id=2 only")
    q(c,"SELECT id FROM t WHERE t.a = 1 OR EXISTS (SELECT cc.k FROM cc WHERE cc.x IN (SELECT t.z FROM d))")
    print("--- (b') filter to id 2 first; expect 2")
    q(c,"SELECT id FROM t WHERE t.id >= 2 AND (t.a = 1 OR EXISTS (SELECT cc.k FROM cc WHERE cc.x IN (SELECT t.z FROM d)))")
    print("--- (c) expect id=2")
    q(c,"SELECT id FROM t WHERE EXISTS (SELECT cc.k FROM cc WHERE cc.x IN (SELECT t.z FROM d))")
finally: s.stop()
