"""A heap slot a long rollback has retired is freed and taken by another transaction before the rollback's TXN_ABORT;
then kill -9. usage: h43_rollback_slot.py [filler_rows] [mode]
mode 'hit' (default): kill once another session's committed row stands in a slot the rollback gave up
mode 'control': the same, the kill after ROLLBACK is answered
mode 'btree': the same as 'hit' over BTREE relations, killed after the same number of inserts"""
import sys,threading,re
from h43_lib import *
N=int(sys.argv[1]) if len(sys.argv)>1 else 200000; mode=sys.argv[2] if len(sys.argv)>2 else 'hit'
kind='BTREE' if mode=='btree' else 'HEAP'
for attempt in range(6):
    s=Srv('rbslot',27350+attempt,dict(cores=2,buffer_pool_frames=65536,txn_lifetime_ceiling_ms=200000)); assert s.start(),s.tail()
    a=s.c(200)
    def q(c,sql):
        rows,tag,err=c.fetch(sql)
        if err is not None: raise SystemExit(f'{sql[:80]} -> {err}')
        return rows,tag
    q(a,f'CREATE TABLE h (id int64 PRIMARY KEY, v int64) {kind}'); q(a,'CREATE TABLE z (id int64 PRIMARY KEY, v int64) BTREE')
    q(a,'INSERT INTO h VALUES '+','.join(f'({i},0)' for i in range(1,51)))
    L=s.c(200); q(L,'BEGIN')
    for b in range(1,60000,1000): q(L,'INSERT INTO z VALUES '+','.join(f'({i},0)' for i in range(b,b+1000)))
    for _ in range(N//60000): q(L,'UPDATE z SET v = v + 1')  # more to compensate, under the 65,536 borrows of max_locks_per_txn
    mine={}
    for i in range(1000,1400):
        m=re.search(r'page=(\d+) slot=(\d+)',q(L,f'INSERT INTO h VALUES ({i},7)')[1]); mine[m.groups() if m else i]=i
    t0=time.time(); done=[]
    def rb():
        try: L.fetch('ROLLBACK')
        except Exception: return
        done.append(time.time()-t0)
    th=threading.Thread(target=rb); th.start()
    acked=[]; hit=None; k=5000
    while not done and time.time()-t0<30:
        k+=1
        _,tag,err=a.fetch(f'INSERT INTO h VALUES ({k},9)')
        if err is not None: print('insert',err); break
        acked.append(k); m=re.search(r'page=(\d+) slot=(\d+)',tag)
        if m and m.groups() in mine and mode!='control': hit=(k,m.groups(),mine[m.groups()]); break
        if mode=='btree' and len(acked)>=800: hit='btree: no slot is named'; break
        time.sleep(0.002)
    if mode=='control': th.join()
    before=bool(done); s.kill(); th.join()
    print(f'attempt {attempt}: inserts acked {len(acked)}, hit {hit}, rollback answered before the kill: {before} {done}, at {time.time()-t0:.2f} s',flush=True)
    if (hit and not before) or mode=='control':
        ok=s.start(); print('mount', 'OK' if ok else 'REFUSED')
        if not ok:
            print(s.tail(700)); print('second try','OK' if s.start() else 'REFUSED')
        else:
            c=s.c(); got={int(r[0]):r[1] for r in q(c,'SELECT id,v FROM h')[0]}
            print('acked rows missing',[x for x in acked if x not in got][:10],'loser rows standing',[x for x in got if 1000<=x<1400][:10],'rows',len(got)); s.term()
        break
