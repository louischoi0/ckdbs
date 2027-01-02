"""Deterministic: a REPEATABLE READ view opened first, then rows move and a structure is built; every later read of the old view must answer the old state."""
from h42 import *
cores=int(sys.argv[1]); s=Srv('oldview',cores,27210,extra='durability = relaxed'); a=s.c(); b=s.c()
bad=0
def chk(what,got,want):
    global bad
    ok=sorted(map(tuple,got))==sorted(map(tuple,want)) if isinstance(got,list) else False
    if not ok: bad+=1
    print('ok ' if ok else '***', what, '' if ok else f'got {got} want {want}')
n=0
for kind in('BTREE','HEAP'):
  for ro in('',' READ ONLY'):
    for build in('CREATE INDEX i{n} ON t{n}(k)','CREATE INDEX i{n} ON t{n}(k) COVERING (v)','CREATE UNIQUE INDEX i{n} ON t{n}(u)','TX','REINDEX','CREATE CABIN ON t{n}(k)','CABINDROP'):
      for move in('UPDATE t{n} SET k = 9, v = 9 WHERE k = 1','DELETE FROM t{n} WHERE k = 1','DI'):
        n+=1
        b.q(f'CREATE TABLE t{n} (id int64 PRIMARY KEY, k int64, v int64, u int64) {kind}')
        b.q(f'INSERT INTO t{n} VALUES (1,1,10,101),(2,1,20,102),(3,2,30,103),(4,2,40,104)')
        if build=='REINDEX': b.q(f'CREATE INDEX i{n} ON t{n}(k)')
        if build=='CABINDROP': b.q(f'CREATE CABIN ON t{n}(k)'); [b.q(f'SELECT id FROM t{n} WHERE k = {k}') for k in(1,2,9) for _ in range(4)]
        a.q('BEGIN ISOLATION LEVEL REPEATABLE READ'+ro); want=a.q(f'SELECT id, k, v, u FROM t{n}')
        if move=='DI': b.q(f'DELETE FROM t{n} WHERE k = 1'); b.q(f'INSERT INTO t{n} VALUES (1,2,77,101),(2,2,78,105)') if kind=='BTREE' else b.q(f'INSERT INTO t{n} VALUES (11,2,77,101),(12,2,78,105)')
        else: b.q(move.format(n=n))
        try:
            if build=='TX': b.q('BEGIN'); b.q(f'CREATE INDEX i{n} ON t{n}(k)'); b.q('COMMIT')
            elif build=='REINDEX': b.q(f'REINDEX INDEX i{n}')
            elif build=='CABINDROP': b.q(f'DROP CABIN ON t{n}(k)'); b.q(f'CREATE CABIN ON t{n}(k)'); [b.q(f'SELECT id FROM t{n} WHERE k = {k}') for k in(1,2,9) for _ in range(4)]
            else:
                b.q(build.format(n=n))
                if 'CABIN' in build: [b.q(f'SELECT id FROM t{n} WHERE k = {k}') for k in(1,2,9) for _ in range(4)]
        except E as e: print('build',e)
        tag=f'{kind}{ro} [{build}] [{move[:10]}] '
        try:
            for k in(1,2,9): chk(tag+f'k={k}',a.q(f'SELECT id, k, v, u FROM t{n} WHERE k = {k}'),[r for r in want if r[1]==k])
            chk(tag+'range',a.q(f'SELECT id, k, v, u FROM t{n} WHERE k BETWEEN 0 AND 5'),want)
            chk(tag+'u',a.q(f'SELECT id, k, v, u FROM t{n} WHERE u = 101'),[r for r in want if r[3]==101])
            chk(tag+'ord',a.q(f'SELECT id, k, v, u FROM t{n} ORDER BY k LIMIT 10'),want)
            chk(tag+'sum',a.q(f'SELECT SUM(v) FROM t{n} WHERE k = 1'),[[30]])
            if not ro:   # a write of the old view: refused, never UPDATED 0
                r=a.try_(f'UPDATE t{n} SET v = 1 WHERE k = 1'); 
                if 'ERR' not in str(r) : bad+=1; print('***',tag,'write answered',r,a.tag)
        except E as e: print('refused',tag,str(e)[:140])
        a.rb()
print('cells',n,'bad',bad); s.stop()
