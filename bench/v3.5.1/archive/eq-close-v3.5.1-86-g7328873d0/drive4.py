import os,subprocess,time,json,sys
R=os.environ['HOME']+'/eq-close-run'; HC="8-23"; SC="0-7"; KP=15794; PP=15434
SRV='/home/ukjin/workspaces/ckdbs/.claude/worktrees/eq-commit-that-wrote-nothing/tools/eqbench/servers.sh'
ROUNDS=int(sys.argv[1]) if len(sys.argv)>1 else 3
open(R+'/drive4.pid','w').write(str(os.getpid()))
def st(s):
    l=time.strftime('%FT%TZ',time.gmtime())+' '+s
    open(R+'/status4','w').write(l+'\n'); open(R+'/timeline4','a').write(l+'\n')
def sh(*a): return subprocess.run(list(a),capture_output=True,text=True,check=True).stdout.strip()
def quiet():
    while True:
        b=subprocess.run(["pgrep","-f","cc1plus|cmake --build|ctest|kds_tests|cargo build|rustc"],capture_output=True,text=True).stdout.split()
        def snap():
            v=list(map(int,open('/proc/stat').readline().split()[1:])); return sum(v),v[3]+v[4]
        t0,i0=snap(); time.sleep(3); t1,i1=snap(); busy=100*(1-(i1-i0)/max(1,t1-t0))
        if not b and busy<=8: return busy
        st(f'gate busy={busy:.1f} builds={len(b)}'); time.sleep(5)
def cell(rnd,tag,engine,binary=None,dur=None):
    out=f'{R}/json4/r{rnd}-{tag}.json'
    if os.path.exists(out): return
    busy=quiet()
    open(out[:-5]+'.host.txt','w').write(f'{time.strftime("%FT%TZ",time.gmtime())}\n{open("/proc/loadavg").read()}busy_pct {busy:.1f}\n')
    kpid=None
    if engine=='kds':
        d=R+'/work4'
        try:
            o=open(d+'/pid').read().strip()
            if o and os.path.exists('/proc/'+o): subprocess.run(['kill',o]); time.sleep(1)
        except OSError: pass
        kpid=sh(SRV,'kds-up',R+'/bin/'+binary,d,str(KP),dur,SC)
        ea=['--engine','kds','--kds',f'127.0.0.1:{KP}','--kds-durability',dur]; cpu=f'pid:{kpid}'
    else:
        subprocess.run([SRV,'pg-down'],capture_output=True)
        v=sh(SRV,'pg-up',str(PP)); sh(SRV,'pin','eq-pg',SC)
        open(f'{R}/json4/r{rnd}-pg-version.txt','w').write(v+'\n')
        ea=['--engine','pg','--pg',f'host=127.0.0.1 port={PP} user=postgres dbname=bench']; cpu='cgroup:'+sh(SRV,'cgroup','eq-pg')
    args=['taskset','-c',HC,R+'/bin/eqbench']+ea+['--scenario','s5','--seed','1','--server-cpu',cpu,'--status',R+'/status4.cell','--json',out+'.part','--set','terminals=4']
    st('cell '+tag); t0=time.time()
    with open(out[:-5]+'.stderr','w') as e: rc=subprocess.run(args,stdout=subprocess.DEVNULL,stderr=e).returncode
    if kpid:
        subprocess.run(['kill',kpid])
        for _ in range(100):
            if not os.path.exists('/proc/'+kpid): break
            time.sleep(.1)
        else: subprocess.run(['kill','-9',kpid])
        subprocess.run(['cp',R+'/work4/data/kds.log',out[:-5]+'.serverlog'],stderr=subprocess.DEVNULL)
    open(out[:-5]+'.rc','w').write(f'{rc} {time.time()-t0:.1f}s\n')
    if os.path.exists(out+'.part'): os.rename(out+'.part',out)
    else: json.dump({'failed':True,'rc':rc},open(out,'w'))
for rnd in range(1,ROUNDS+1):
    for dur in ('group','strict'):
        order=['old','new'] if (rnd+(dur=='strict'))%2==1 else ['new','old']
        for v in order: cell(rnd,f'kds-{v}-{dur}','kds',f'kds_{v}',dur)
    cell(rnd,'pg','pg')
subprocess.run([SRV,'pg-down'],capture_output=True)
st('ALL DONE'); open(R+'/done4','w').write('')
