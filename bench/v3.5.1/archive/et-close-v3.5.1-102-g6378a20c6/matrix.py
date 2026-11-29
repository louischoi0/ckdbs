import os,subprocess,sys,time,json
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import drive
R=drive.R; S2=drive.S2; WT='/home/ukjin/workspaces/ckdbs/.claude/worktrees/et-sync-only-what-was-written'
SRV=WT+'/tools/eqbench/servers.sh'; PP=15434
def st(s):
    l=time.strftime('%FT%TZ',time.gmtime())+' '+s
    open(S2+'/status','w').write(l+'\n'); open(S2+'/timeline','a').write(l+'\n'); open(S2+'/heartbeat','w').write(str(time.time()))
def sh(*a): return subprocess.run(list(a),capture_output=True,text=True,check=True).stdout.strip()
def quiet(tag):
    w=0
    while True:
        b=subprocess.run(["pgrep","-f","cc1plus|cmake --build|ctest|kds_tests|cargo build|rustc"],capture_output=True,text=True).stdout.split()
        def snap():
            v=list(map(int,open('/proc/stat').readline().split()[1:])); return sum(v),v[3]+v[4]
        t0,i0=snap(); time.sleep(3); t1,i1=snap(); busy=100*(1-(i1-i0)/max(1,t1-t0))
        if (not b and busy<=8) or w>=150:
            open(f'{S2}/runs/{tag}.host','w').write(f'{time.strftime("%FT%TZ",time.gmtime())} load {open("/proc/loadavg").read().strip()} busy {busy:.1f} builds {len(b)} gatewait {w}\n'); return
        st(f'gate {tag} busy={busy:.1f} builds={len(b)}'); time.sleep(5); w+=8
def kds(tag,v,dur,extra='',seconds=5):
    if os.path.exists(f'{S2}/runs/{tag}/done'): return
    quiet(tag); st('run '+tag); drive.run_kds(tag,'kds_'+v,dur,extra,seconds)
def pg(tag,seconds=5):
    if os.path.exists(f'{S2}/runs/{tag}/done'): return
    quiet(tag); st('run '+tag); out=f'{S2}/runs/{tag}'; os.makedirs(out,exist_ok=True)
    subprocess.run([SRV,'pg-down'],capture_output=True)
    v=sh(SRV,'pg-up',str(PP)); sh(SRV,'pin','eq-pg','0-7'); open(out+'/version.txt','w').write(v+'\n')
    cpu='cgroup:'+sh(SRV,'cgroup','eq-pg')
    a=['taskset','-c','8-23',R+'/bin/eqbench','--engine','pg','--pg',f'host=127.0.0.1 port={PP} user=postgres dbname=bench','--scenario','s5','--seed','1','--server-cpu',cpu,'--status',out+'/status','--json',out+'/s5.json','--set','terminals=1','--set','alone=2000','--set',f'seconds={seconds}']
    rc=subprocess.run(a,stdout=subprocess.DEVNULL,stderr=open(out+'/eq.stderr','w')).returncode
    open(out+'/rc','w').write(str(rc)); subprocess.run([SRV,'pg-down'],capture_output=True); open(out+'/done','w').write('1')
def eg(tag,v,dur='strict'):
    if os.path.exists(f'{S2}/runs/{tag}/done'): return
    quiet(tag); st('run '+tag); out=f'{S2}/runs/{tag}'; os.makedirs(out,exist_ok=True); d=out+'/work'; subprocess.run(['rm','-rf',d]); os.makedirs(d+'/data'); port=15796
    open(d+'/kds.conf','w').write(f"data_file = {d}/data/kds.db\ncores = 1\nport = {port}\ndurability = {dur}\nlog_dir = {d}/data\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 65536\n")
    import socket
    srv=subprocess.Popen(['taskset','-c','0-7',R+'/bin/kds_'+v,'--config',d+'/kds.conf'],stdout=open(d+'/stdout.log','w'),stderr=subprocess.STDOUT)
    for _ in range(300):
        try: socket.create_connection(('127.0.0.1',port),1).close(); break
        except OSError: time.sleep(.2)
    rc=subprocess.run(['taskset','-c','8-23','python3',WT+'/tools/eg_s0_premise.py','--engine','kds','--port',str(port),'--pid',str(srv.pid),'--settle','30','--json',out+'/eg.json'],stdout=open(out+'/eg.stdout','w'),stderr=subprocess.STDOUT).returncode
    srv.terminate(); srv.wait(); subprocess.run(['rm','-rf',d]); open(out+'/rc','w').write(str(rc)); open(out+'/done','w').write('1')
def pair(fn,tagbase,rnd,*a,**k):
    order=['old','new'] if rnd%2==1 else ['new','old']
    for v in order: fn(f'{tagbase}-{v}-r{rnd}',v,*a,**k)
if __name__=='__main__':
    which=sys.argv[1]
    if which=='main':
        for r in (1,2,3):
            pair(kds,'A-strict',r,'strict')
            pg(f'PG-r{r}')
            pair(kds,'B-strict-ckpt200',r,'strict','checkpoint_interval_ms = 200')
            pair(kds,'C-group',r,'group')
    if which=='a5':
        for r in (1,2,3):
            pair(kds,'A5-strict-held',r,'strict','checkpoint_interval_ms = 600000')
        pair(kds,'C5-group-held',1,'group','checkpoint_interval_ms = 600000'); pair(kds,'C5-group-held',2,'group','checkpoint_interval_ms = 600000'); pair(kds,'C5-group-held',3,'group','checkpoint_interval_ms = 600000')
    if which=='more':
        for r in (4,5,6,7):
            pair(kds,'A5-strict-held',r,'strict','checkpoint_interval_ms = 600000')
            pair(kds,'B-strict-ckpt200',r,'strict','checkpoint_interval_ms = 200')
    if which=='tail':
        pair(kds,'D-mix60',1,'strict','',60)
        for r in (1,2,3): pair(eg,'F-eg',r)
    st('DONE '+which); open(S2+'/done-'+which,'w').write('1')
