from h42 import *
s=Srv('lat',2,27201); c=s.c(); c.q('CREATE TABLE a (id int64 PRIMARY KEY, v int64)'); c.q('INSERT INTO a VALUES (1,1),(2,2)')
def t(f,n=50):
    a=time.time()
    for _ in range(n): f()
    return round((time.time()-a)/n*1e3,3)
print('select',t(lambda:c.q('SELECT * FROM a')),'update',t(lambda:c.q('UPDATE a SET v=v+1 WHERE id=1')))
c.q('SET DURABILITY RELAXED') if 1 else 0
print('relaxed upd',t(lambda:c.q('UPDATE a SET v=v+1 WHERE id=1')))
def tx(): c.q('BEGIN'); c.q('UPDATE a SET v=v+1 WHERE id=1'); c.q('COMMIT')
print('tx',t(tx)); s.stop()
