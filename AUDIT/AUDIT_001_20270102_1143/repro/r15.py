from srv import *
s=Srv('r15a',port=25992)
try:
    c=s.c(); q(c,"CREATE TABLE w (id int64 PRIMARY KEY, a int64)"); q(c,"INSERT INTO w VALUES (1,1)")
    q(c,"BEGIN"); q(c,"CREATE TABLE t (id int64 PRIMARY KEY, v varchar(32) CABIN)"); q(c,"DROP CABIN ON t(v)"); q(c,"ROLLBACK")
    print('--- is another session able to write?'); c2=s.c(); q(c2,"INSERT INTO w VALUES (2,2)"); q(c2,"SELECT * FROM w")
finally: s.kill()
s=Srv('r15a',port=25992,fresh=False); c=s.c(); print('--- after restart'); q(c,"SELECT * FROM w"); q(c,"INSERT INTO w VALUES (3,3)"); s.stop()
s=Srv('r15d',port=25992)
try:
    c=s.c(); print('--- 15-4')
    for x in ["CREATE TABLE t (id int64 PRIMARY KEY, x int64, d decimal(10,2))","INSERT INTO t VALUES (1,5,1.25)","BEGIN","ALTER TABLE t ALTER COLUMN d TYPE decimal(12,2)","ALTER TABLE t RENAME COLUMN d TO e","ALTER TABLE t RENAME COLUMN x TO d","ROLLBACK","SELECT * FROM t","SELECT d FROM t","SELECT e FROM t","SELECT x FROM t","ALTER TABLE t RENAME COLUMN d TO z"]: q(c,x)
finally: s.stop()
