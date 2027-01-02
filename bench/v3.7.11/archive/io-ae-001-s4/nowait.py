# Read-only: does a refused RWF_NOWAIT read start the device read by itself?
import os,random,time
p=os.path.expanduser("~/bench-runs/io-ae-001/s1/ae.db")
n=os.path.getsize(p)//8192
for advice in ("NORMAL","RANDOM"):
    fd=os.open(p,os.O_RDONLY)
    os.posix_fadvise(fd,0,0,getattr(os,"POSIX_FADV_"+advice))
    pages=random.sample(range(1000,n),64); buf=bytearray(8192)
    for q in pages: os.posix_fadvise(fd,q*8192,8192,os.POSIX_FADV_DONTNEED)
    def ask(q):
        try: return os.preadv(fd,[buf],q*8192,os.RWF_NOWAIT)==8192
        except BlockingIOError: return False
    t=time.perf_counter(); first=sum(map(ask,pages)); took=(time.perf_counter()-t)*1e6
    out=[]
    for d in (0.0002,0.0005,0.001,0.005):
        time.sleep(d); out.append((round((time.perf_counter()-t)*1e6),sum(map(ask,pages))))
    print(advice,"served at the first ask",first,"of 64, asks took %.0f us;"%took,"served again at (us, of 64):",out)
    os.close(fd)
