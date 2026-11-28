import os,time,statistics as S
os.chdir(os.path.dirname(os.path.abspath(__file__)))
N=2000
fs=[os.open(f'seg{i}',os.O_RDWR|os.O_CREAT,0o644) for i in range(5)]
for f in fs:
    os.write(f,b'\0'*(8<<20)); os.fsync(f)
buf=b'x'*2360
def run(nsync,label):
    ts=[]; off=0
    for k in range(N):
        t0=time.perf_counter()
        os.pwrite(fs[4],buf,off); off+=2360
        for f in fs[5-nsync:]: os.fdatasync(f)
        ts.append((time.perf_counter()-t0)*1e6)
    ts.sort(); print(label,'p0 %.1f p50 %.1f p95 %.1f p99 %.1f mean %.1f'%(ts[0],ts[N//2],ts[int(N*.95)],ts[int(N*.99)],S.mean(ts)))
def clean(label):
    ts=[]
    for k in range(N):
        t0=time.perf_counter(); os.fdatasync(fs[0]); ts.append((time.perf_counter()-t0)*1e6)
    ts.sort(); print(label,'p0 %.1f p50 %.1f p95 %.1f mean %.1f'%(ts[0],ts[N//2],ts[int(N*.95)],S.mean(ts)))
for r in range(2):
    run(1,'pwrite 2.36KB + fdatasync tail only (1 file)')
    run(5,'pwrite 2.36KB + fdatasync 5 files (tail dirty, 4 clean)')
    clean('fdatasync of a clean file')
