"""AUDIT_002's core-scaling cells: interleaved arms, a fresh server a cell.
  cells.py <out.jsonl> <reps> <arms a=path,b=path> <cores list> <cells list>
A cell is shape:conns_per_core:depth:rows:rels:durability; rels 0 = one a connection.
Reactors on P cores 0..k-1, clients on E cores 8-23. Each row: client figures,
server CPU, and the numeric deltas of the contention counters."""
import subprocess, sys, os, time, shutil, socket, json, re
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(H, '../../../tools'))
import kwp
B = os.path.expanduser('~/bench-runs/audit-002'); SECS = float(os.environ.get('SECS', 4)); WAL = os.environ.get('WALDIR', '')
CL = ','.join(map(str, range(8, 24))); PORT = 27400; PERF = os.environ.get('PERF')
def cpu(pid): 
    f = open(f'/proc/{pid}/stat').read().rsplit(')', 1)[1].split(); return (int(f[11]) + int(f[12])) / os.sysconf('SC_CLK_TCK')
def meta(c):
    try: rows, _, err = c.fetch("SELECT * FROM sys.meta")
    except Exception: return {}
    return {r[1]: float(r[2]) for r in rows or [] if r[2] and re.fullmatch(r'-?\d+(\.\d+)?', str(r[2]))}
def cell(arm, path, k, spec):
    shape, per, depth, rows, rels, dur = spec.split(':'); conns = int(per) * k; rels = int(rels) or conns
    d = f'{B}/run'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d); w = f'{WAL}/audit002wal' if WAL else ''
    if w: shutil.rmtree(w, ignore_errors=True); os.makedirs(w)
    open(d + '/k.conf', 'w').write(f'data_file = {d}/kds.db\ncores = {k}\nreactor_cpus = {",".join(map(str, range(k)))}\nbuffer_pool_frames = 65536\nport = {PORT}\nlog_dir = {d}\ndurability = {dur}\n' + (f'wal_dir = {w}\n' if w else '') + os.environ.get('CONF', '').replace(';', '\n') + '\n')
    p = subprocess.Popen([path, '--config', d + '/k.conf'], stdout=open(d + '/out', 'w'), stderr=subprocess.STDOUT, cwd=d)
    try:
        for _ in range(1800):
            try: socket.create_connection(('127.0.0.1', PORT), 0.2).close(); break
            except OSError: time.sleep(0.05)
        L = lambda *a: subprocess.run([B + '/bin/load', str(PORT), *map(str, a), CL], capture_output=True, text=True)
        r = L('setup', 1, 1, rows, rels, 0, 0); assert r.returncode == 0, r.stderr
        c = kwp.Connection('127.0.0.1', PORT, timeout=20); m0 = meta(c); c0 = cpu(p.pid)
        pf = subprocess.Popen(['sh', '-c', PERF.replace('PID', str(p.pid)).replace('OUT', f'{B}/perf-{arm}-{k}-{shape}')]) if PERF else None
        r = L(shape, conns, depth, rows, rels, SECS, 1); c1 = cpu(p.pid); m1 = meta(c)
        if pf: pf.wait()
        tps, err, *q = r.stdout.split() if r.returncode == 0 else (0, -1)
        return dict(arm=arm, cores=k, cell=spec, tps=float(tps), load=open('/proc/loadavg').read().split()[0], io=open('/proc/pressure/io').readline().split()[1], errs=int(err), lat=list(map(float, q)), cpu_s=c1 - c0, note=r.stderr.strip()[:200], meta={x: m1[x] - m0.get(x, 0) for x in m1 if m1[x] != m0.get(x, 0)})
    finally: p.terminate(); p.wait(180)
if __name__ == '__main__':
    out, reps, arms, cores, cells = sys.argv[1:6]; arms = [a.split('=') for a in arms.split(',')]
    for spec in cells.split(','):
        for k in map(int, cores.split(',')):
            got = {}
            for rep in range(int(reps)):
                for a, path in (arms if rep % 2 == 0 else arms[::-1]):
                    r = cell(a, path, k, spec); open(out, 'a').write(json.dumps(r) + '\n'); got.setdefault(a, []).append(r)
            b = sorted(x['tps'] for x in got[arms[0][0]])[int(reps) // 2] or 1
            for a, xs in got.items():
                t = sorted(x['tps'] for x in xs); m = t[len(t) // 2]; x = xs[-1]
                print(f'{spec:34} k={k} {a:8} {m:>9.0f} {100 * (m / b - 1):+6.1f}% [{t[0]:.0f}-{t[-1]:.0f}] p50 {x["lat"][1] if x["lat"] else 0:.0f} p99 {x["lat"][3] if x["lat"] else 0:.0f} err {sum(y["errs"] for y in xs)} cpu {x["cpu_s"]:.1f} {x["note"][:90]}', flush=True)
