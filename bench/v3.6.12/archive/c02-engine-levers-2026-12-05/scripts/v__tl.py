import json,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line): return dict(m.split('=',1) for m in line.split() if '=' in m)
rep=sys.argv[1]; a=int(sys.argv[2]); b=int(sys.argv[3])
d=json.load(open(base+rep+'/driver.json'))
w0=d['window']['start_unix_ns']/1e9
tps=d['series']['tps_1s']; n=len(tps)
ev=[];lo=-1e18;hi=1e18
for line in open(sp+rep+'.cklines',errors='replace'):
    u=int(line.split()[0])
    if 'checkpoint] run:' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        lo=max(lo,u-e-1); hi=min(hi,u-e)
        ev.append((s,'RUN start core=%s pages=%s dur=%.2f logpark=%.2f datapark=%.2f'%(k['core'],k['pages'],e-s,int(k['log_park_us'])/1e6,int(k['data_park_us'])/1e6)))
        ev.append((e,'RUN end'))
    elif 'wal] roll' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        lo=max(lo,u-e-1); hi=min(hi,u-e)
        ev.append((s,'roll seg=%s hold_us=%s gate_us=%s segs=%s'%(k['seg'],k['hold_us'],k['sync_gate_us'],k['sync_segs'])))
    elif 'anchor' in line:
        k=kv(line)
        ev.append((None,u,'anchor core=%s redo_seg=%d ckpt_seg=%d'%(k['core'],int(k['redo_start'])>>26,int(k['checkpoint_lsn'])>>26)))
off=(lo+hi)/2
out=[]
for x in ev:
    if x[0] is None: t=x[1]-w0+0.5; out.append((t,'~'+x[2]))
    else: out.append((x[0]+off-w0,x[1]))
out.sort()
i=0
for sec in range(a,b):
    print('%4d tps %5d'%(sec,tps[sec]), ' | '.join('%.2f %s'%(t-sec,s) for t,s in out if sec<=t<sec+1))
