from srv import *
s=Srv('r11',port=25995)
try:
    a=s.c()
    for x in ["CREATE TABLE t (id int64 PRIMARY KEY, x int64)","CREATE TABLE e (id int64 PRIMARY KEY, x int64)","INSERT INTO t VALUES (1,30),(2,10),(3,20)"]: q(a,x)
    print('-- 11-4: NOT IN over empty: expect 3 rows'); q(a,"SELECT id FROM t WHERE x NOT IN ((SELECT x FROM e))"); q(a,"SELECT id FROM t WHERE x NOT IN (SELECT x FROM e)")
    print('-- 11-5'); q(a,"SELECT x+0, id FROM t ORDER BY 18446744073709551617")
    print('-- 11-1'); q(a,"CREATE TABLE b1 (id int64 PRIMARY KEY, k int64)"); q(a,"CREATE TABLE b2 (id int64 PRIMARY KEY, k int64)")
    for n in ('b1','b2'):
        for h in range(2): q(a,f"INSERT INTO {n} VALUES "+",".join(f"({h*1000+i+1},{i})" for i in range(1000)),True)
    q(a,"SELECT b1.id + 0 FROM b1, b2 WHERE b1.id = b2.id AND b1.id = 5"); q(a,"SELECT b1.id FROM b1, b2 WHERE b1.id = b2.id AND b1.id = 5"); q(a,"SELECT b1.id + 0 FROM b1 JOIN b2 ON b1.id = b2.id WHERE b1.id = 5")
finally: s.stop()
