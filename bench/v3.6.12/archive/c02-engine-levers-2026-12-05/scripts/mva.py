# machine repairman via exact MVA: N customers, think Z, single FIFO server S
def mva(N,Z,S):
    q=0.0
    for n in range(1,N+1):
        R=S*(1+q)
        X=n/(Z+R)
        q=X*R
    return X,R,q
N=16
# calibrate S so that Wq = R-S = 2.51 ms with X=1363/s (Z = N/X - R)
X_t=817858/600.0/1000 # per ms
best=None
for S100 in range(30,74):
    S=S100/100
    for Z100 in range(300,1200,5):
        Z=Z100/100
        X,R,q=mva(N,Z,S)
        err=abs(X-X_t)/X_t+abs((R-S)-2.51)/2.51
        if best is None or err<best[0]: best=(err,S,Z,X,R)
print('calibrated',best)
_,S,Z,X,R=best
for d in (0.02,0.05,0.07,0.10,0.15,0.20):
    X2,R2,q2=mva(N,Z,S-d)
    # payment cycle = Z+R ; all-terminal txn cycle scales with payment cycle (fixed mix) => cycle_txn = 16/(X/0.4475)
    c1=16/(X/0.4475); c2=16/(X2/0.4475)
    print(f"hold cut {d*1000:.0f}us: X {X*1000:.0f}->{X2*1000:.0f}/s (+{(X2/X-1)*100:.1f}%), R {R:.2f}->{R2:.2f} ms, per-txn cycle {c1:.3f}->{c2:.3f} ms (cut {c1-c2:.3f}), multiplier {(c1-c2)/ (d*0.4475):.2f} per payment-weighted hold cut")
print('--- validation against set-aside rep: Z + 2.2*1.19 ms')
for dz in (2.0,2.4,2.66,3.0):
    X2,R2,q2=mva(N,Z+dz,S)
    print(f"dZ {dz}: X {X2*1000:.0f}/s ({(X2/X-1)*100:+.1f}%), Wq {R2-S:.2f} ms  [measured: 1168/s (-14.3%), Wq 2.15 ms]")
print('--- alt calibrations: lower-variance service approximated by scaling; sensitivity of result to S (keeping X fixed by Z)')
for S2 in (0.55,0.60,0.65,0.70):
    # find Z giving X_t
    lo,hi=1.0,20.0
    for _ in range(60):
        mid=(lo+hi)/2
        Xm,Rm,_=mva(N,mid,S2)
        if Xm>X_t: lo=mid
        else: hi=mid
    Xa,Ra,_=mva(N,lo,S2); Xb,Rb,_=mva(N,lo,S2-0.05); Xc,Rc,_=mva(N,lo+2.66,S2)
    print(f"S={S2}: Z={lo:.2f} Wq={Ra-S2:.2f}; -50us hold => X {(Xb/Xa-1)*100:+.1f}% ; +2.66 Z => X {(Xc/Xa-1)*100:+.1f}% Wq {Rc-S2:.2f}")
