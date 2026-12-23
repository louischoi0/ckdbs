#!/usr/bin/env python3
"""kill -9 under load, then mount: every acknowledged INSERT must be there. usage: kill.py <server> <dir> <rounds>"""
import os, shutil, signal, socket, subprocess, sys, threading, time, random
server, d, rounds = sys.argv[1], sys.argv[2], int(sys.argv[3])
shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
P = 15861
open(d + '/kds.conf', 'w').write(f"data_file = {d}/kds.db\nlog_dir = {d}\nlog_file = kds.log\nlisten_address = 127.0.0.1\nport = {P}\ndebug_text_port = {P+1}\nbuffer_pool_frames = 16384\ncores = 4\ndurability = group\nwal_sync_gap_us = 800\ncheckpoint_interval_ms = 1000\n")
class C:
    def __init__(s):
        s.k = socket.create_connection(('127.0.0.1', P + 1), timeout=30); s.f = s.k.makefile('rb')
    def q(s, t):
        s.k.sendall(t.encode() + b'\n'); l = s.f.readline()
        if not l.endswith(b'\n'): raise EOFError
        return [l.decode().rstrip('\n')]
def up():
    p = subprocess.Popen([server, '--config', d + '/kds.conf'], stdout=open(d + '/out', 'a'), stderr=subprocess.STDOUT)
    for _ in range(600):
        try: return p, C()
        except OSError:
            if p.poll() is not None: sys.exit('server exited: ' + open(d + '/out').read()[-800:])
            time.sleep(.05)
    sys.exit('no listen')
p, c = up(); print(c.q('CREATE TABLE t (id int64 PRIMARY KEY, v int64) BTREE'))
random.seed(8); acked = set(); nextk = [1]; lk = threading.Lock(); tot = 0
for r in range(rounds):
    n = [1, 8, 16, 3, 12][r % 5]; mine = [set() for _ in range(n)]; errs = []
    def w(i):
        try:
            x = C()
            while True:
                with lk: k = nextk[0]; nextk[0] += 1
                a = x.q(f'INSERT INTO t VALUES ({k}, {k * 7})')
                if a[-1].startswith('ERR'): errs.append(a[-1]); return
                mine[i].add(k)
        except (EOFError, OSError): pass
    ts = [threading.Thread(target=w, args=(i,)) for i in range(n)]; [t.start() for t in ts]
    time.sleep(2 + random.random() * 2); p.send_signal(signal.SIGKILL); p.wait(); [t.join() for t in ts]
    new = set().union(*mine); acked |= new; p, c = up()
    lost = wrong = 0
    for k in (new if r < rounds - 1 else acked):
        a = ' '.join(c.q(f'SELECT v FROM t WHERE id = {k}'))
        if not a.endswith(str(k * 7)): lost += 1; ex = (k, a)
    print(f'round {r}: {n} sessions, {len(new)} acknowledged, {lost} missing after the mount, errors {errs[:1]}', ex if lost else '')
p.terminate(); p.wait(); print('clean stop', p.returncode, 'acknowledged in all', len(acked))
