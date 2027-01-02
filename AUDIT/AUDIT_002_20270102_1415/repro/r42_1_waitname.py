"""42-1: a wait on a key window or a unique key is refused as 'a bound assertion's group' on relations with no assertion."""
from h42 import *
s=Srv('waitname',1,27211,extra='durability = relaxed'); a=s.c(); b=s.c()
a.q('CREATE TABLE t (id int64 PRIMARY KEY, k int64, v int64)'); a.q('INSERT INTO t VALUES (5,1,0),(6,2,0)')
for what,hold,ask in (('no WHERE','UPDATE t SET v = 1 WHERE id = 5','UPDATE t SET v = 2'),
 ('window from 0','UPDATE t SET v = 1 WHERE id = 5','UPDATE t SET v = 2 WHERE id < 9'),
 ('window from 3','UPDATE t SET v = 1 WHERE id = 5','UPDATE t SET v = 2 WHERE id >= 3'),
 ('control: one row','UPDATE t SET v = 1 WHERE id = 5','UPDATE t SET v = 2 WHERE id = 5')):
    a.q('BEGIN'); a.q(hold); print(f'[{what}]',b.try_(ask)); a.q('ROLLBACK')
    try: b.q(ask); print('   after the rollback: ok')
    except E as e: print('   after',e)
s.stop()
