import os, sys, time, signal
sys.path.insert(0, 'tools')
import dk_close as dk
D = os.path.expanduser('~/bench-runs/gd/s2')
cores = int(sys.argv[1])
B = D + '/kds_server.A.b838f688d'
srv = [dk.Server(B, D + '/diag', f'd{i}', 15796 + i, cores, [3, 2, 1, 0][:cores]) for i in range(3)]
def threads(pid):
    out = {}
    for t in os.listdir(f'/proc/{pid}/task'):
        try:
            name = open(f'/proc/{pid}/task/{t}/comm').read().strip()
            out[t] = (name, int(open(f'/proc/{pid}/task/{t}/schedstat').read().split()[0]))
        except OSError:
            pass
    return out
def state(pid):
    return [l.split(':')[1].strip() for l in open(f'/proc/{pid}/status') if l.startswith('State')][0]
try:
    print('all running, 2 s:')
    t0 = [threads(s.proc.pid) for s in srv]; time.sleep(2); t1 = [threads(s.proc.pid) for s in srv]
    for i in range(3):
        print(i, state(srv[i].proc.pid), {t1[i][t][0] + ':' + t: round((t1[i][t][1] - t0[i][t][1]) / 2e3) for t in t1[i] if t in t0[i] and t1[i][t][1] != t0[i][t][1]})
    for alone in range(3):
        for i, s in enumerate(srv):
            os.kill(s.proc.pid, signal.SIGCONT if i == alone else signal.SIGSTOP)
        time.sleep(0.3)
        t0 = [threads(s.proc.pid) for s in srv]; time.sleep(2); t1 = [threads(s.proc.pid) for s in srv]
        print('alone', alone)
        for i in range(3):
            print(' ', i, state(srv[i].proc.pid), 'us/s', round(sum(t1[i][t][1] - t0[i][t][1] for t in t1[i] if t in t0[i]) / 2e3),
                  {t1[i][t][0]: round((t1[i][t][1] - t0[i][t][1]) / 2e3) for t in t1[i] if t in t0[i] and t1[i][t][1] != t0[i][t][1]})
finally:
    for s in srv:
        os.kill(s.proc.pid, signal.SIGCONT); s.stop()
