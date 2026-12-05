import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def sim(rep, b_us, K_ms, scale=1.0, a_ms=0.072, D0=None, label=''):
    d=json.load(open(B+rep+'/driver.json'))
    s=d['series']; tps=s['tps_1s']; mean=sum(tps)/600
    lam0=d['inputs']['deliveries_queued']/600.0
    D = 110.0*(scale if D0 is None else 1) if D0 is None else D0
    # fine time step 0.1 s
    dt=0.1
    q=[]  # FIFO of arrival times (floats) aggregated: use fluid with cohort list
    cohorts=[] # [arrival_time, count]
    done=[] # (resp_time, count)
    queued=0.0; completed=0.0
    cap_series=[]
    for step in range(6000):
        t=step*dt
        lam=lam0*scale*tps[int(t)]/mean
        arr=lam*dt
        cohorts.append([t,arr]); queued+=arr
        w=a_ms+b_us*D/1000.0
        cyc=10*w+K_ms
        mu=1000.0/cyc
        can=mu*dt
        if step%600==0: cap_series.append(round(mu,1))
        while can>1e-12 and cohorts:
            c=cohorts[0]
            take=min(c[1],can)
            c[1]-=take; can-=take
            done.append((t+dt-c[0]+cyc/1000.0,take)); completed+=take
            D+=take*9.86/168/10
            if c[1]<=1e-12: cohorts.pop(0)
    done.sort()
    tot=sum(x[1] for x in done); acc=0; p50=p90=None
    for r,cnt in done:
        acc+=cnt
        if p50 is None and acc>=0.5*tot: p50=r
        if p90 is None and acc>=0.9*tot: p90=r
    backlog=sum(c[1] for c in cohorts)
    print('%-34s %s b=%.2fus K=%.2f scale=%.1f: queued %.0f completed %.0f ratio %.3f p50 %.2fs p90 %.1fs backlog %.0f capacity/min-start %s endD=%.0f'%(label,rep,b_us,K_ms,scale,queued,completed,completed/queued,p50,p90,backlog,cap_series,D))
for rep,K in [('rep1',3.44),('rep2',3.57),('rep3',4.34)]:
    sim(rep,1.65,K,label='today (validation)')
print()
for rep,K in [('rep1',3.44),('rep2',3.57),('rep3',4.34)]:
    sim(rep,1.05,K,label='W2 slot pre-scan (-36%/leaf)')
    sim(rep,0.80,K,label='W2 optimistic (-52%/leaf)')
    sim(rep,0.03,K,label='W3/W4 bypass (30 ns/leaf)')
print()
for rep,K in [('rep1',3.44),('rep3',4.34)]:
    sim(rep,1.65,K,scale=1.4,label='+40% today engine')
    sim(rep,1.05,K,scale=1.4,label='+40% W2')
    sim(rep,0.03,K,scale=1.4,label='+40% W3/W4')
    sim(rep,0.03,K+1.0,scale=1.4,label='+40% W3/W4, K +1 ms')
    sim(rep,0.0,K+1.6,scale=1.4,a_ms=0.05,label='+40% W4, K +1.6 ms')
