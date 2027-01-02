from srv import *
s=Srv('bud'+os.environ['KB'],port=25979,cores=2,extra='max_rows_touched = 10000')
try:
    a=s.c()
    for x in ["CREATE TABLE t (id int64 PRIMARY KEY, v int64)","CREATE TABLE u (id int64 PRIMARY KEY, w int64)","INSERT INTO t VALUES "+",".join(f"({i},{i})" for i in range(1,301)),"INSERT INTO u VALUES "+",".join(f"({i},{1000+i})" for i in range(1,101))]: q(a,x,True)
    for w in ["v IN (SELECT w FROM u)","v = (SELECT w FROM u WHERE w = 1050)","EXISTS (SELECT id FROM u WHERE w = 5)"]:
        for x in (f"SELECT id FROM t WHERE {w}",f"DELETE FROM t WHERE {w}"): print(x[:70],'=>',q(a,x,True)[:110])
finally: s.stop()
