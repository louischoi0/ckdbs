from srv import *
s=Srv('r22r',port=25987,extra='durability = relaxed\nmax_wal_size_mb = 1024')
try:
    a=s.c(); q(a,"CREATE TABLE t (id int64 PRIMARY KEY, k int64, v varchar(3000))"); q(a,"CREATE INDEX ix ON t (k) COVERING (v)")
    t0=time.time(); n=0; err=None
    while n<66000:
        m=min(64,66000-n); r=q(a,"INSERT INTO t VALUES "+",".join(f"({n+i+1},{n+i+1},'v{n+i+1}')" for i in range(m)),True)
        if 'buffer pool full' in r: time.sleep(0.1); continue
        if r.startswith(('ERR','EXC')): err=r; break
        n+=m
        if n%8192==0: print(n,round(time.time()-t0,1),flush=True)
    print('stopped after',n,err,round(time.time()-t0,1))
    for x in ["INSERT INTO t VALUES (900000,900000,'x')","SELECT id FROM t WHERE k = 5","SELECT COUNT(*) FROM t","DROP INDEX ix","INSERT INTO t VALUES (900000,900000,'x')"]: q(a,x)
finally: s.stop()
