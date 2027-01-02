from srv import *
s=Srv('r11b',port=25995)
try:
    a=s.c()
    for n in ('b1','b2'):
        q(a,f"CREATE TABLE {n} (id int64 PRIMARY KEY, k int64)",True)
        for h in range(2): q(a,f"INSERT INTO {n} VALUES "+",".join(f"({h*1000+i+1},{i})" for i in range(1000)),True)
    for sql in ["SELECT COUNT(*) FROM b1, b2 WHERE b1.id = b2.id","SELECT b1.id * 2 FROM b1, b2 WHERE b1.id = b2.id LIMIT 3","SELECT b1.id * 2 FROM b1 JOIN b2 ON b1.id = b2.id LIMIT 3"]:
        t=time.time(); q(a,sql); print('   s',round(time.time()-t,2))
finally: s.stop()
