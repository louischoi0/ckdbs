"""Hand-picked edges. 'S' lines run on SQLite too and are compared; 'P' lines are printed."""
import sqlite3
from h41_srv import *
s=Srv('edge',port=27198); c=s.c(); L=sqlite3.connect(':memory:',isolation_level=None); L.execute('PRAGMA case_sensitive_like=ON')
def k(sql): return c.fetch(sql)
def both(sql,lite=None):
    _,t,e=k(sql); 
    if e: print('SETUP',sql[:150],e)
    L.execute(lite or sql)
n=b=0
def S(sql,order=False,lite=None):
    global n,b
    n+=1; r,t,e=k(sql)
    try: w=[tuple(None if x is None else str(x) for x in z) for z in L.execute(lite or sql).fetchall()]
    except Exception as x: w='lite '+str(x)
    g=[tuple(z) for z in r] if not e else 'ERR '+str(e)[:170]
    if e is None and not isinstance(w,str) and not order: g,w=sorted(g,key=repr),sorted(w,key=repr)
    if g!=w: b+=1; print('!=',sql[:260],'\n    kds',str(g)[:330],'\n    lit',str(w)[:330])
def P(sql):
    r,t,e=k(sql); print('P ',sql[:230],'\n    ',('ERR '+str(e)[:230]) if e else str((t[:50],r[:8]))[:330])
both("CREATE TABLE t (id int64 PRIMARY KEY, a int32 NULL, b int32 NOT NULL, s varchar(16) NULL, c int64 NOT NULL)")
both("CREATE TABLE u (id int64 PRIMARY KEY, a int32 NULL, b int32 NOT NULL, s varchar(16) NULL, c int64 NOT NULL)")
for t in 'tu':
    both(f"INSERT INTO {t} VALUES "+', '.join(f"({i}, {'NULL' if i%7==0 else i%5}, {i%4}, {'NULL' if i%9==0 else repr('s'+str(i%6)+'x'*(i%3)*9)}, {i*i%11})" for i in (range(1,41) if t=='t' else range(5,60,2))))
k("CREATE INDEX tb ON t (b, c)"); k("CREATE INDEX ub ON u (b)"); k("CREATE INDEX uc ON u (c, b)")
both("CREATE VIEW vp AS SELECT id, a, b, s, c FROM u WHERE b = 1")
both("CREATE VIEW vn AS SELECT id, a, b FROM u WHERE a IS NULL")
both("CREATE VIEW vj (i, x, y) AS SELECT t.id, t.a, u.c FROM t JOIN u ON u.id = t.id WHERE u.b = 3")
both("CREATE VIEW vl AS SELECT id, b, c FROM t ORDER BY id LIMIT 7")
both("CREATE VIEW vd AS SELECT DISTINCT b, a FROM t")
both("CREATE VIEW vg (b, n, m) AS SELECT b, COUNT(*), MAX(c) FROM t GROUP BY b")
both("CREATE VIEW vu (i, b) AS SELECT id, b FROM t UNION ALL SELECT id, b FROM u")
both("CREATE VIEW vs AS SELECT id, a, b FROM t WHERE b IN (SELECT u.b FROM u WHERE u.c > 4)")
J=['LEFT JOIN','RIGHT JOIN','FULL JOIN']
for v in ('vp','vn','vs'):
    for j in J+['JOIN']:
        S(f"SELECT t.id, v.id, v.b FROM t {j} {v} AS v ON v.id = t.id")
        S(f"SELECT t.id, v.id FROM t {j} {v} AS v ON v.id = t.id AND t.b = 2")
        S(f"SELECT t.id, v.id FROM t {j} {v} AS v ON v.id = t.id WHERE v.id IS NULL")
        S(f"SELECT t.id, v.id FROM t {j} {v} AS v ON v.id = t.id WHERE t.b = 1 AND (v.a IS NULL OR v.a > 2)")
        S(f"SELECT v.id, t.id FROM {v} AS v {j} t ON v.id = t.id")
        S(f"SELECT v.id, t.id, COUNT(*) FROM {v} AS v {j} t ON v.b = t.b AND t.id < 9 GROUP BY v.id, t.id")
for j in J:
    S(f"SELECT t.id, v.i, v.y FROM t {j} vj AS v ON v.i = t.id")
    S(f"SELECT t.id, v.i, v.y FROM t {j} vj AS v ON v.i = t.id WHERE v.y IS NULL AND t.b = 3")
    S(f"SELECT t.id, u.id FROM t {j} u ON u.id = t.id WHERE u.b = 1")
    S(f"SELECT t.id, u.id FROM t {j} u ON u.id = t.id AND u.b = 1 AND t.b = 1")
    S(f"SELECT t.id, u.id FROM t {j} u ON u.id = t.id WHERE t.a IS NULL")
    S(f"SELECT t.id, u.id FROM t {j} u ON u.id = t.id WHERE COALESCE(u.b, 9) = 9")
    S(f"SELECT t.id, u.id FROM t {j} u ON t.b = 99")
    S(f"SELECT t.id, u.id FROM t {j} u ON u.a = t.a AND u.b = t.b WHERE t.id < 12 OR t.id IS NULL")
    S(f"SELECT COUNT(*), COUNT(u.id), COUNT(t.id) FROM t {j} u ON u.a = t.a AND u.s = t.s")
for x in ("SELECT id, b FROM vl WHERE b = 1","SELECT id FROM vl WHERE id > 5","SELECT b, a FROM vd WHERE a = 2","SELECT b, n, m FROM vg WHERE n > 9 AND b > 1","SELECT i, b FROM vu WHERE b = 1 AND i < 20","SELECT COUNT(*) FROM vl","SELECT COUNT(*) FROM vu WHERE i = 7","SELECT d.id FROM (SELECT id, b FROM t ORDER BY c DESC, id LIMIT 6) AS d WHERE d.b = 0","SELECT d.b, d.n FROM (SELECT b, COUNT(*) AS n FROM t WHERE c > 3 GROUP BY b) AS d WHERE d.n > 4","SELECT d.id FROM (SELECT id, b FROM t UNION SELECT id, b FROM u) AS d WHERE d.b = 2 AND d.id > 20",
 "SELECT t.id, d.n FROM t LEFT JOIN (SELECT b, COUNT(*) AS n FROM u WHERE b > 1 GROUP BY b) AS d ON d.b = t.b WHERE t.id < 12",
 "SELECT b FROM t UNION SELECT b FROM u WHERE b > 1 EXCEPT SELECT b FROM u WHERE b = 3","SELECT b FROM t INTERSECT SELECT a FROM u EXCEPT SELECT b FROM t WHERE b = 1","SELECT a FROM t UNION SELECT a FROM u ORDER BY 1 DESC LIMIT 3" ,
 "SELECT a FROM t EXCEPT SELECT a FROM u WHERE a > 1","SELECT a FROM t INTERSECT SELECT a FROM u WHERE a IS NULL",
 "SELECT t.id FROM t, u WHERE t.id = u.id AND t.b = u.b","SELECT t.id FROM t CROSS JOIN u WHERE t.id = u.id + 1 AND u.b = 1",
 "SELECT b, COUNT(*) FROM t GROUP BY b HAVING SUM(a) > 15 OR MIN(a) IS NULL","SELECT b, COUNT(DISTINCT a), SUM(c) FROM t WHERE a IS NOT NULL GROUP BY b HAVING COUNT(DISTINCT a) > 3","SELECT COUNT(*), SUM(a), MIN(s), MAX(s) FROM t WHERE id > 1000","SELECT b, SUM(a) FROM t WHERE id > 1000 GROUP BY b","SELECT COUNT(*) FROM t WHERE id > 1000 HAVING COUNT(*) > 0","SELECT SUM(a * 2 + b), COUNT(*) + 1 FROM t","SELECT MAX(c) - MIN(c) FROM t WHERE b = 2",
 "SELECT id, (SELECT MAX(u.c) FROM u WHERE u.b = t.b AND u.id > t.id) FROM t","SELECT id FROM t WHERE (SELECT COUNT(*) FROM u WHERE u.b = t.b AND u.id < t.id) = 3","SELECT id FROM t WHERE a = (SELECT u.a FROM u WHERE u.id = 999)","SELECT id FROM t WHERE a NOT IN (SELECT u.a FROM u WHERE u.b = 1)","SELECT id FROM t WHERE a NOT IN (SELECT u.a FROM u WHERE u.b = 1 AND u.a IS NOT NULL)","SELECT id FROM t WHERE NOT (a IN (SELECT u.a FROM u WHERE u.b = 99))",
 "SELECT id FROM t WHERE EXISTS (SELECT u.id FROM u WHERE u.b = t.b AND u.c = t.c AND EXISTS (SELECT t2.id FROM t AS t2 WHERE t2.id = u.id AND t2.b < t.b + 1))","SELECT id FROM t WHERE b = 1 AND (a = 1 OR a IS NULL) AND NOT (c = 3 OR c = 5)","SELECT id FROM t WHERE (b = 1 AND c = 1) OR (b = 1 AND c = 9) OR (b = 1 AND a IS NULL)","SELECT id FROM t WHERE b IN (1, 1, 2, 2) AND c IN (1, 1, 4)","SELECT id FROM t WHERE b = 1 AND b = 1 AND b >= 1 AND b <= 1","SELECT id FROM t WHERE b = 1 AND b = 2","SELECT id FROM t WHERE b > 1 AND b > 2 AND b < 9 AND b < 8","SELECT id FROM t WHERE b BETWEEN 2 AND 1","SELECT id FROM t WHERE NOT (b BETWEEN 2 AND 1)","SELECT id FROM t WHERE NOT (a = 1 AND b = 1)","SELECT id FROM t WHERE NOT (a = 1 OR s IS NULL)","SELECT id FROM t WHERE s LIKE '%%'","SELECT id FROM t WHERE s LIKE '_'","SELECT id FROM t WHERE s LIKE ''","SELECT id FROM t WHERE s LIKE '%1%x'","SELECT id FROM t WHERE s NOT LIKE 's_'",
 "SELECT id FROM t WHERE id IN (3, 1, 2, 3) AND id > 1","SELECT id FROM t WHERE id > 5 AND id < 3","SELECT id FROM t WHERE id > -5","SELECT id FROM t WHERE id >= 9223372036854775807","SELECT id FROM t WHERE id > -9223372036854775808 AND id < 9223372036854775807","SELECT id FROM t WHERE id < 0","SELECT id FROM t WHERE id BETWEEN -10 AND 3","SELECT id FROM t WHERE id = 4503599627370497","SELECT id FROM t WHERE id > 4503599627370495","SELECT id FROM t WHERE id != 5 AND id != 6 AND id < 9","SELECT COALESCE(a, b), NULLIF(a, b) FROM t","SELECT CASE a WHEN 1 THEN 'one' WHEN 2 THEN 'two' ELSE 'n' END FROM t","SELECT CASE WHEN a > 1 THEN 1 END FROM t","SELECT id % 3, 0 - id % 3 FROM t","SELECT LENGTH(s), UPPER(s), s || 'z' FROM t"): S(x)
for x in ("SELECT id FROM t ORDER BY id LIMIT 18446744073709551615 OFFSET 38","SELECT id FROM t ORDER BY a DESC, id LIMIT 18446744073709551615 OFFSET 38","SELECT id FROM t ORDER BY a DESC, id LIMIT 18446744073709551615 OFFSET 2","SELECT id FROM t ORDER BY b, c, id LIMIT 18446744073709551610 OFFSET 10","SELECT id FROM t WHERE b = 1 ORDER BY id DESC LIMIT 18446744073709551615 OFFSET 8","SELECT DISTINCT b FROM t ORDER BY b LIMIT 18446744073709551615 OFFSET 2","SELECT id FROM t LIMIT 18446744073709551615 OFFSET 37"):
    S(x,True,x.replace('18446744073709551615','100').replace('18446744073709551610','100').replace('a DESC','a DESC NULLS FIRST'))
for x in ("SELECT id FROM t ORDER BY a % 3 DESC, id LIMIT 5","SELECT b AS id, id AS b FROM t ORDER BY b LIMIT 5","SELECT id AS x, c AS id FROM t ORDER BY id, x LIMIT 5","SELECT a AS c, c AS a FROM t WHERE a IS NOT NULL ORDER BY c, a LIMIT 6","SELECT b, COUNT(*) AS n FROM t GROUP BY b ORDER BY n DESC, b DESC LIMIT 2","SELECT DISTINCT c, b FROM t ORDER BY b DESC, c LIMIT 4 OFFSET 1","SELECT t.id, u.id FROM t JOIN u ON u.b = t.b ORDER BY u.id DESC, t.id LIMIT 5 OFFSET 3","SELECT t.id FROM t JOIN u ON u.id = t.id ORDER BY t.id DESC LIMIT 4","SELECT t.id FROM t JOIN u ON u.b = t.b WHERE t.id < 9 ORDER BY t.id LIMIT 4 OFFSET 13"): S(x,True)
print(f'compared {n} differing {b}')
k("CREATE TABLE e (id int64 PRIMARY KEY, i8 int8 NOT NULL, u64 uint64 NOT NULL, d decimal(10,2) NOT NULL, w decimal(30,2) NOT NULL, dt date NOT NULL, ts timestamp NOT NULL, ch char(3) NOT NULL, f float64 NOT NULL, bo bool NOT NULL, by bytea NOT NULL, v varchar(16) NOT NULL)")
k("INSERT INTO e VALUES (1, 1, 1, '1.00', '1.00', '2026-10-01', '2026-10-01 00:00:00', 'abc', 0.1, 1, '00', 'abc'), (2, -1, 18446744073709551615, '1.01', '1.01', '2026-10-02', '2026-10-01 12:30:00.000001', 'ab', 9007199254740992, 0, '', 'ab'), (3, 127, 9223372036854775808, '-1.00', '-1.00', '1969-12-31', '1969-12-31 23:59:59.5', 'a', 3, 0, '0000', 'a')")
for t in range(2):
    if t: [k(f"CREATE INDEX e{i} ON e ({x})") for i,x in enumerate(('i8','u64','d','w','dt','ts','ch','f','by','v'))]; print('--- indexed')
    for w in ("u64 = -1","u64 > -1","u64 >= 0","u64 < 9223372036854775808","u64 IN (-1, 1)","u64 BETWEEN -5 AND 2","u64 = 18446744073709551616","i8 = 255","i8 IN (-129, 127)","i8 < 300","i8 > 9223372036854775808","d = 1.005","d > 1.005","d < '1.005'","d = 1","d >= 1.0","d = 100000000000","d < 100000000000","w = 1.0","dt = '2026-10-1'","ts = '2026-10-01'","ts > '2026-10-01 00:00'","ts = '2026-10-01 12:30:00.0000014'","ts >= '2026-10-01T00:00:00'","ch = 'abcd'","ch < 'abcd'","ch >= 'abcd'","ch != 'abcd'","ch IN ('abcd', 'ab')","ch LIKE 'ab_'","ch BETWEEN 'ab' AND 'abz'","f = 9007199254740993","f > 9007199254740993","f = '1e-1'","f < 1e-400","bo = 2","bo IN (0, 1)","by = '00'","by > ''","by < '0000'","by = '0'","dt = 20727","v > 'ab' AND v < 'abc1'"):
        r,_,e_=k(f"SELECT id FROM e WHERE {w}"); print('  ',w,'->',('ERR '+str(e_)[:110]) if e_ else ','.join(x[0] for x in r),end=' ;')
        r2,_,e2=k(f"SELECT id + 0 FROM e WHERE {w}")
        if (e_ is None and e2 is None and sorted(r)!=sorted(r2)): print('   <<<< LAYER DIFFERS',r2)
        else: print('' if bool(e_)==bool(e2) else '   layer: '+(str(e2)[:110] if e2 else ','.join(x[0] for x in r2)))
k("INSERT INTO t VALUES (100, NULL, 7, 'ab ab', 3)")
for x in ("UPDATE t SET c = c + 1 WHERE b = 1 AND c BETWEEN 0 AND 100","SELECT COUNT(*), SUM(c) FROM t WHERE b = 1","UPDATE t SET (a, b) = (b, 5) WHERE id = 1 RETURNING a, b, a + b","SELECT 7 / 2, 0 - 7 / 2, 7 % 3, (0 - 7) % 3, MOD(0 - 7, 3)","SELECT ROUND(CAST('-1.005' AS decimal(10,3)), 2), TRUNC(CAST('-1.009' AS decimal(10,3)), 2), CEIL(CAST('-1.5' AS decimal(10,1))), FLOOR(CAST('-1.5' AS decimal(10,1)))","SELECT GREATEST(1, NULL, 3), LEAST(NULL, 2), NULLIF(1, 1)","SELECT LPAD('abc', 2, 'x'), RPAD('abc', 6, 'xy'), LPAD('a', 3, ''), POSITION('' IN 'abc'), POSITION('c' IN 'abc'), REPLACE('aaa', 'a', 'bb'), REPLACE('abc', '', 'x')","SELECT SUBSTRING('abcdef', 0, 3), SUBSTRING('abcdef', 5, 10), TRIM('  a  '), LTRIM('  a '), RTRIM(' a  ')","SELECT CAST('2026-01-31' AS date) + CAST('1 month' AS interval), CAST('2026-03-31' AS date) - CAST('1 month' AS interval), CAST('2024-02-29' AS date) - CAST('1 year' AS interval)","SELECT CAST('2026-03-01' AS date) - CAST('2026-02-01' AS date), CAST('1900-01-01' AS date) - 1","SELECT CAST(ts AS date), DATE(ts) FROM e","SELECT CAST('1.5' AS decimal(10,1)) * CAST('1.5' AS decimal(10,1)), CAST('10.00' AS decimal(10,2)) / CAST('3.00' AS decimal(10,2))","SELECT SUM(u64) FROM e","SELECT MAX(u64), MIN(u64) FROM e","SELECT AVG(d), AVG(w) FROM e","SELECT id FROM t ORDER BY id LIMIT 0","SELECT NULL AND 1 = 0, NULL OR 1 = 1, NOT NULL"): P(x)
s.stop(); s.clean()
