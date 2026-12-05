# Closed-loop model of C02's 16 terminals over the warehouse row (W) and ten district rows (D).
# Not the engine: a queueing model calibrated to rep1 of DBC-C02-ICR-KDS-0015. Times in microseconds.
import heapq, random, sys
def run(order='WD', seed=1, T=30e6, no_hold=1000.0, ex_hold=5500.0, pay1=40.0, pay2=300.0,
        commit=2600.0, wake=(20.0,150.0), pre_pay=150.0, pre_no=900.0, other=2100.0, wake_one=False,
        terminals=16, commit_scale=1.0, retry_cost=0.0, dynamic=False):
    rnd=random.Random(seed); ev=[]; seq=[0]; now=[0.0]
    def at(t,fn): seq[0]+=1; heapq.heappush(ev,(t,seq[0],fn))
    class Lock:
        __slots__=('held','waiters')
        def __init__(s): s.held=False; s.waiters=[]
    W=Lock(); D=[Lock() for _ in range(10)]
    st=dict(n=0,pay=0,no=0,wW=0.0,wWn=0,wDp=0.0,wDpn=0,wDn=0.0,wDnn=0,holdW=0.0,restarts=0)
    def ex(m,cv=0.3):
        if m<=0: return 0.0
        k=1.0/(cv*cv); return rnd.gammavariate(k,m/k)
    def acquire(lock,cont,acc):
        if not lock.held: lock.held=True; cont(); return
        box=[now[0]]; st[acc[1]]+=1
        def retry():
            st[acc[0]]+=now[0]-box[0]
            if not lock.held: lock.held=True; cont()
            else: box[0]=now[0]; st[acc[1]]+=1; lock.waiters.append(retry)
        lock.waiters.append(retry)
    def release(lock):
        lock.held=False; ws=lock.waiters; lock.waiters=[]
        if not ws: return
        if wake_one:
            w=ws.pop(0); lock.waiters=ws; at(now[0]+rnd.uniform(*wake),w)
        else:
            for w in ws: at(now[0]+rnd.uniform(*wake),w)
    def cwait(): return ex(commit*commit_scale,0.6)
    def terminal():
        r=rnd.random()
        if r<0.4475:
            d=D[rnd.randrange(10)]
            def done(): st['pay']+=1; st['n']+=1; terminal()
            def body(tW):
                def fin():
                    st['holdW']+=now[0]-tW; release(W); release(d); at(now[0]+cwait(),done)
                at(now[0]+ex(pay2),fin)
            def d_then_w():
                def gotD():
                    def gotW():
                        tW=now[0]; at(now[0]+ex(pay1),lambda: body(tW))
                    acquire(W,gotW,('wW','wWn'))
                acquire(d,gotD,('wDp','wDpn'))
            def w_then_d():
                def gotW():
                    tW=now[0]
                    def askD():
                        if dynamic and d.held:
                            # the call is rolled back, W released, and it runs again claiming D first
                            st['restarts']+=1; st['holdW']+=now[0]-tW
                            at(now[0]+retry_cost,lambda:(release(W),d_then_w()))
                        else:
                            acquire(d,lambda: body(tW),('wDp','wDpn'))
                    at(now[0]+ex(pay1),askD)
                acquire(W,gotW,('wW','wWn'))
            at(now[0]+ex(pre_pay), w_then_d if order=='WD' else d_then_w)
        elif r<0.4475+0.469:
            d=D[rnd.randrange(10)]; explicit=rnd.random()<0.091
            def done(): st['no']+=1; st['n']+=1; terminal()
            def gotD():
                def fin(): release(d); at(now[0]+cwait(),done)
                at(now[0]+ex(ex_hold if explicit else no_hold,0.4),fin)
            at(now[0]+ex(pre_no),lambda: acquire(d,gotD,('wDn','wDnn')))
        else:
            def done(): st['n']+=1; terminal()
            at(now[0]+ex(other,0.8),done)
    for _ in range(terminals): at(rnd.uniform(0,5000),terminal)
    warm=T*0.1; base=None; tb=0
    while ev:
        t,_,fn=heapq.heappop(ev)
        if t>T: break
        now[0]=t
        if base is None and t>=warm: base=dict(st); tb=t
        fn()
    d={k:st[k]-base[k] for k in st}; dur=T-tb
    return dict(cycle_ms=terminals*dur/d['n']/1000, W_ms_per_pay=d['wW']/d['pay']/1000, W_waits_per_pay=d['wWn']/d['pay'],
                D_us_per_pay=d['wDp']/d['pay'], D_us_per_no=d['wDn']/d['no'], holdW_us=d['holdW']/d['pay'],
                lock_ms_per_txn=(d['wW']+d['wDp']+d['wDn'])/d['n']/1000, restarts_per_pay=d['restarts']/d['pay'])
def avg(**kw):
    r=[run(seed=s,**kw) for s in (1,2,3)]
    return {k:round(sum(x[k] for x in r)/len(r),3) for k in r[0]}
if __name__=='__main__':
    cases=[('base (today, calibrated)',{}),
      ('validation: commit x1.41 (set-aside rep)',dict(commit_scale=1.41)),
      ('L1 static: D claimed before W',dict(order='DW')),
      ('L1 dynamic: blocked holder restarts claiming D first, 40us restart',dict(dynamic=True,retry_cost=40.0)),
      ('wake-one',dict(wake_one=True)),
      ('wake latency 5-30us',dict(wake=(5.0,30.0))),
      ('NO hold -50us (template only)',dict(no_hold=950.0)),
      ('NO hold -100us',dict(no_hold=900.0)),
      ('NO hold -250us',dict(no_hold=750.0)),
      ('Payment hold -50us',dict(pay2=250.0)),
      ('explicit NO hold -1.0ms (65 round trips x 15us)',dict(ex_hold=4500.0)),
      ('commit 1.6ms alone',dict(commit_scale=0.615)),
      ('commit 1.6ms + L1 static',dict(commit_scale=0.615,order='DW')),
      ('L1 dynamic + NO hold -250 + pay -50 + wake 5-30',dict(dynamic=True,retry_cost=40.0,no_hold=750.0,pay2=250.0,wake=(5.0,30.0))),
      ('all of the above + commit 1.6ms',dict(dynamic=True,retry_cost=40.0,no_hold=750.0,pay2=250.0,wake=(5.0,30.0),commit_scale=0.615)),
      ('calibration B (lower contention): base',dict(no_hold=880.0,ex_hold=4500.0,pay2=260.0,wake=(15.0,90.0))),
      ('calibration B: L1 static',dict(no_hold=880.0,ex_hold=4500.0,pay2=260.0,wake=(15.0,90.0),order='DW')),
      ('calibration B: L1 dynamic',dict(no_hold=880.0,ex_hold=4500.0,pay2=260.0,wake=(15.0,90.0),dynamic=True,retry_cost=40.0)),
    ]
    for name,kw in cases: print('%-70s'%name, avg(**kw))
