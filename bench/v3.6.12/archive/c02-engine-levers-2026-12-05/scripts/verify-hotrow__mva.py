# Closed single-station MVA (machine repair, exponential): N terminals, think Z between warehouse visits, service S at the row.
def mva(N,Z,S):
    Q=0.0
    for n in range(1,N+1):
        R=S*(1+Q); X=n/(Z+R); Q=X*R
    return X,R-S,R   # visits per ms, wait, residence
N=16; p=0.4475
C=5.25; W_meas=2.515
# calibrate S so that W matches with Z = C/p - W - S
best=None
for i in range(300,1000):
    S=i/1000.0; Z=C/p-W_meas-S
    X,W,R=mva(N,Z,S)
    if best is None or abs(W-W_meas)<best[0]: best=(abs(W-W_meas),S,Z,X,W)
_,S,Z,X,W=best
print('calibrated S=%.3f ms Z=%.3f ms  pay/s=%.0f  W=%.3f  cycle=%.3f'%(S,Z,X*1000,W,p*(Z+W+S)))
def cyc(Z,S):
    X,W,R=mva(N,Z,S); return p*(Z+W+S),W,X*1000
# set-aside: commit wait a writing commit 2.88 -> 4.07, 0.93 of txns write
dZ=(4.07-2.88)*0.93/p
c,w,x=cyc(Z+dZ,S); print('set-aside predicted: cycle %.3f W %.3f (measured cycle 6.146, W 2.149) pay/s %.0f (measured 1168)'%(c,w,x))
# HOT-1: the district wait (237-289 us a Payment) leaves the hold and is paid outside it, grown by g
for dw in (0.237,0.289):
    for grow in (1.0,1.5,2.0):
        c,w,x=cyc(Z+dw*grow,S-dw); print('HOT-1 dw=%.3f grow=%.1f: cycle %.3f (cut %.3f) W %.3f'%(dw,grow,c,C-c if False else p*(Z+W+S)-c,w))
# commit wait -1 ms alone, and with HOT-1
c,w,x=cyc(Z-1.0*0.93/p,S); print('commit -1ms alone: cycle %.3f cut %.3f W %.3f'%(c,p*(Z+W+S)-c,w))
c,w,x=cyc(Z-1.0*0.93/p+0.26*1.5,S-0.26); print('commit -1ms + HOT-1: cycle %.3f cut %.3f W %.3f'%(c,p*(Z+W+S)-c,w))
for d in (0.05,0.1):
    c,w,x=cyc(Z,S-d); print('hold -%.0f us: cut %.3f ms (slope %.1f us cycle per us hold)'%(d*1000,p*(Z+W+S)-c,(p*(Z+W+S)-c)/d))
