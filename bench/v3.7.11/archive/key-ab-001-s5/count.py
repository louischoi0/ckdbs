import sys,os,argparse,subprocess,threading,time
sys.path.insert(0,'tools')
import key_ab_001_close as k
W=os.path.expanduser('~/bench-runs/key-ab-001-close/run')
a=argparse.Namespace(a=W+'/server-A',b=W+'/'+sys.argv[1],workdir=W+'/perf',rows=200000,sessions=16,cell_s=3)
for arm in ('A','B'):
  with k.server(a,arm,f'{W}/keys3/keys-{arm}',1,131072,k.NO_CHECKPOINT) as s:
    for table in ('int','bnd'):
      for kind in ('read','text'):
        out={}
        t=threading.Thread(target=lambda: out.update(k.cell(s,table,kind,a))); t.start(); time.sleep(0.9)
        st=subprocess.run(['perf','stat','-e','cpu_core/instructions/u,cpu_core/instructions/k,cpu_core/cycles/,cpu_core/branches/u,cpu_core/branch-misses/,cpu_core/L1-dcache-load-misses/,cpu_core/L1-icache-load-misses/','-p',str(s.proc.pid),'sleep','2'],capture_output=True,text=True).stderr
        t.join()
        print(arm,table,kind,round(out['tps']),[(f[1].replace('cpu_core/',''),round(int(f[0].replace(',',''))/2/out['tps'],1)) for f in (l.split() for l in st.splitlines()) if f and 'cpu_core' in ' '.join(f) and f[0][0].isdigit()])
