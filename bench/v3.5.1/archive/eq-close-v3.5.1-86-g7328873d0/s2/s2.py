"""S2: NEW at strict under strace, scenario 5, one terminal.
usage: s2.py <mode: c|t> <outdir>
c = strace -f -c ; t = strace -f -T -ttt -y (per-call lines). Both --seccomp-bpf, filtered to fdatasync,fsync,pwrite64."""
import os,subprocess,sys,time,threading,json
R=os.environ['HOME']+'/eq-close-run'; mode=sys.argv[1]; out=sys.argv[2]; os.makedirs(out,exist_ok=True)
d=out+'/work'; subprocess.run(['rm','-rf',d]); os.makedirs(d+'/data')
port=15793
open(d+'/kds.conf','w').write(f"data_file = {d}/data/kds.db\ncores = 1\nport = {port}\ndurability = strict\nlog_dir = {d}/data\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 65536\n")
flt=['-e','trace=fdatasync,fsync,pwrite64']
sa=['strace','-f','--seccomp-bpf','-o',out+f'/strace-{mode}.txt']+(['-c','-w'] if mode=='c' else ['-T','-ttt','-y','-s','0'])+flt
srv=subprocess.Popen(['taskset','-c','0-7']+sa+[R+'/bin/kds_new','--config',d+'/kds.conf'],stdout=open(d+'/stdout.log','w'),stderr=subprocess.STDOUT)
for _ in range(300):
    try:
        import socket; socket.create_connection(('127.0.0.1',port),1).close(); break
    except OSError: time.sleep(.2)
# the server's own pid (child of strace)
kpid=subprocess.run(['pgrep','-f',f'kds_new --config {d}/kds.conf'],capture_output=True,text=True).stdout.split()
kpid=[p for p in kpid if 'strace' not in open(f'/proc/{p}/cmdline').read()][0]
trans=[]; stop=False
def poll():
    last=None
    while not stop:
        try: s=open(R+'/s2status').read().strip()
        except OSError: s=''
        if s!=last: trans.append((time.time(),s)); last=s
        time.sleep(0.01)
th=threading.Thread(target=poll); th.start()
args=['taskset','-c','8-23',R+'/bin/eqbench','--engine','kds','--kds',f'127.0.0.1:{port}','--kds-durability','strict','--scenario','s5','--seed','1','--server-cpu',f'pid:{kpid}','--status',R+'/s2status','--json',out+f'/s5-{mode}.json','--set','terminals=1','--set','alone=2000','--set','seconds=20']
t0=time.time(); rc=subprocess.run(args,stdout=subprocess.DEVNULL,stderr=open(out+f'/eq-{mode}.stderr','w')).returncode
stop=True; th.join()
subprocess.run(['kill',kpid]); srv.wait()
json.dump(trans,open(out+f'/trans-{mode}.json','w'))
print('rc',rc,'wall',time.time()-t0)
