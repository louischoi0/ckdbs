import sys; from srv import *
s=Srv('n2'+os.environ['KB'],port=25980,cores=1,extra='join_build_max_rows = 0')
a=s.c()
for x in ["CREATE TABLE t (id int64 PRIMARY KEY, v int64)","INSERT INTO t VALUES (1,1),(2,2)"]: q(a,x,True)
for n in (8,9): print(n,q(a,"SELECT q0.id FROM t AS q0 "+" ".join(f"JOIN t AS q{i} ON q{i}.v = q{i-1}.v" for i in range(1,n)),True)[:80])
time.sleep(1); print('server',s.p.poll(), open(s.d+'/out.txt').read()[-260:])
if s.p.poll() is None: s.stop()
