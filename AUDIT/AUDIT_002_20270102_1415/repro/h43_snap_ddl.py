"""Deterministic shapes: an old REPEATABLE READ view beside DDL that rewrites or re-finds rows, and spilled self-assignments."""
import sys,time
from h43_lib import *
conf=dict(a.split('=',1) for a in sys.argv[1:])
s=Srv('snapddl',27310,conf); assert s.start(),s.tail()
def q(c,sql,show=1):
    try:
        rows,tag,err=c.fetch(sql); r=('ERR '+str(err)) if err else (rows if rows else tag)
    except Exception as e: r='EXC '+repr(e); 
    if show: print('   ',sql[:150],'->',str(r)[:420])
    return r
L1=gen('old-zz',300); L2=gen('v-one',300); L3=gen('v-two',300); L4=gen('filler',300)
short=lambda r:str(r)
for kind in('BTREE','HEAP'):
    print('=====',kind)
    a=s.c(); r=s.c()
    # A: DROP COLUMN / PURGE / ADD COLUMN beside an old view whose version is in undo
    q(a,f"CREATE TABLE a (id int64 PRIMARY KEY, k int64, zz varchar(16) NULL, z8 int64 NULL) {kind}",0)
    q(a,f"INSERT INTO a VALUES (1,10,'{L1}',777),(2,20,'short',888)",0)
    print('A. old view, UPDATE, DROP COLUMN, PURGE, ADD COLUMN in the slot')
    q(r,'BEGIN ISOLATION LEVEL REPEATABLE READ'); q(r,'SELECT id,k FROM a')
    q(a,'UPDATE a SET k = k + 1')
    q(a,'ALTER TABLE a DROP COLUMN zz'); q(a,'ALTER TABLE a DROP COLUMN z8'); q(a,'PURGE DROPPED COLUMNS FROM a')
    q(a,'ALTER TABLE a ADD COLUMN nn varchar(16) NULL'); q(a,'ALTER TABLE a ADD COLUMN n8 int64 NULL')
    q(r,'SELECT * FROM a'); q(r,'SELECT id,k,nn,n8 FROM a WHERE id = 1'); q(r,'SELECT id,k FROM a WHERE nn IS NULL'); q(r,'COMMIT')
    q(a,'SELECT * FROM a')
    # B: ALTER COLUMN TYPE beside an old view
    print('B. old view, UPDATE, ALTER COLUMN TYPE')
    q(a,f"CREATE TABLE b (id int64 PRIMARY KEY, k int32, v varchar(16)) {kind} SPARE 3",0)
    q(a,f"INSERT INTO b VALUES (1,10,'{L2}'),(2,20,'x')",0)
    q(r,'BEGIN ISOLATION LEVEL REPEATABLE READ'); q(r,'SELECT id,k FROM b')
    q(a,'UPDATE b SET k = k + 1'); q(a,'DELETE FROM b WHERE id = 2')
    q(a,'ALTER TABLE b ALTER COLUMN k TYPE int64')
    q(r,'SELECT id,k FROM b'); q(r,'SELECT id,k,v FROM b WHERE k = 10'); q(r,'COMMIT'); q(a,'SELECT id,k FROM b')
    # C: an index built after the view
    print('C. old view, UPDATE k, DELETE, CREATE INDEX / REINDEX / PURGE INDEX')
    q(a,f"CREATE TABLE c (id int64 PRIMARY KEY, k int64, u int64, v varchar(16)) {kind}",0)
    q(a,'INSERT INTO c VALUES '+','.join(f"({i},{i%100},{i},'{L2}')" for i in range(1,901)),0)
    q(a,'CREATE INDEX c_old ON c(u)',0)
    q(r,'BEGIN ISOLATION LEVEL REPEATABLE READ'); q(r,'SELECT count(*) FROM c WHERE k = 7')
    q(a,'UPDATE c SET k = 1000 WHERE id = 7'); q(a,'DELETE FROM c WHERE id = 107'); q(a,'UPDATE c SET u = 5000 WHERE id = 207'); q(a,'DELETE FROM c WHERE id = 307')
    time.sleep(0.5)
    q(a,'CREATE INDEX c_k ON c(k)'); q(a,'REINDEX INDEX c_old'); q(a,'PURGE INDEX c_old')
    q(r,'SELECT id FROM c WHERE k = 7'); q(r,'SELECT id FROM c WHERE k = 7 PLAN (ACCESS c INDEX c_k)'); q(r,'SELECT id FROM c WHERE k = 7 PLAN (ACCESS c SCAN)')
    for u in(107,207,307): q(r,f'SELECT id,u FROM c WHERE u = {u}')
    q(r,'SELECT count(*) FROM c'); q(r,'SELECT count(*) FROM c WHERE k >= 0'); q(r,'COMMIT')
    # D: spilled columns assigned from each other, from themselves, and a key move that carries them
    print('D. swap and self-assignment of spilled values, then churn of the same length')
    q(a,f"CREATE TABLE d (id int64 PRIMARY KEY, v varchar(16), w varchar(16), k int64) {kind}",0)
    for i in range(1,40): q(a,f"INSERT INTO d VALUES ({i},'{gen('V%d'%i,300)}','{gen('W%d'%i,300)}',0)",0)
    q(a,'UPDATE d SET v = w, w = v WHERE id < 20'); q(a,'UPDATE d SET v = v WHERE id >= 20'); q(a,'UPDATE d SET w = v WHERE id = 39')
    if kind=='BTREE':
        for i in range(1,20): q(a,f'UPDATE d SET id = {i+100} WHERE id = {i}',0)
    q(a,'DELETE FROM d WHERE id = 38')
    for j in range(300):
        q(a,f"INSERT INTO d VALUES ({1000+j},'{gen('F%d'%j,300)}','{gen('G%d'%j,300)}',0)",0)
        if j%50==0: time.sleep(0.1)
    bad=0
    for x in a.fetch('SELECT id,v,w FROM d WHERE id < 1000')[0]:
        i=int(x[0]); o=i-100 if i>100 else i
        ev,ew=('V%d'%o,'W%d'%o)
        if o<20: ev,ew=ew,ev
        if o==39: ew=ev
        if x[1]!=gen(ev,300) or x[2]!=gen(ew,300): bad+=1; print('   BAD',i,x[1][:20],x[2][:20])
    print('   bad',bad,'rows',a.fetch('SELECT count(*) FROM d')[0])
    for t in'abcd': q(a,f'DROP TABLE {t}',0)
s.term()
