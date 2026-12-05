import sys,re,json,statistics as st
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/commit')
import timeline
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
S='/tmp/claude-1000/s/400469866438/scratchpad/'
rep=sys.argv[1] if len(sys.argv)>1 else 'rep1'
tps,ckfrac,rt,ck,off,w0=timeline.run(rep)
cks=[]
for line in open(S+rep+'.cklines'):
    if 'checkpoint] run:' in line:
        kv={k:int(v) for k,v in re.findall(r'(\w+)=(\d+)',line)}
        a=kv['start_ns']/1e9+off-w0
        if 0<=a<600: cks.append((a,kv))
print('start  core wall_ms pages MB/s  steps gate_parks log_park_ms data_park_ms flush_busy  tps[-2..+2]')
rows=[]
for a,kv in cks:
    w=kv['wall_us']/1e3
    rate=kv['pages']*8192/1e6/(w/1e3) if w>0 else 0
    s=int(a)
    around=[tps[i] if 0<=i<600 else -1 for i in range(s-2,s+4)]
    rows.append((a,kv['core'],w,kv['pages'],rate,kv['steps'],kv['gate_parks'],kv['log_park_us']/1e3,kv['data_park_us']/1e3,kv['latch_flush_busy'],around))
for r in rows[18:62]:
    print('%6.1f %3d %7.0f %6d %5.0f %5d %5d %9.0f %9.0f %5d   %s'%r)
ws=[r[2] for r in rows]
print('wall ms deciles',[round(sorted(ws)[int(len(ws)*q/10)]) for q in range(10)],'max',round(max(ws)))
print('sum wall s',sum(ws)/1e3,'sum log_park s',sum(r[7] for r in rows)/1e3,'sum data_park s',sum(r[8] for r in rows)/1e3, 'pages',sum(r[3] for r in rows))
short=[r for r in rows if r[2]<500]; long=[r for r in rows if r[2]>=500]
print('short n',len(short),'mean wall',st.mean(r[2] for r in short),'mean pages',st.mean(r[3] for r in short),'MB/s',st.mean(r[4] for r in short))
print('long  n',len(long),'mean wall',st.mean(r[2] for r in long),'mean pages',st.mean(r[3] for r in long),'MB/s',st.mean(r[4] for r in long))
