import os,subprocess,time,json,sys
R=os.environ['HOME']+'/er-close-run'; HC="8-23"; SC="0-7"; KP=15811; PP=15434
SRV=R+'/bin/servers.sh'
open(R+'/drive.pid','w').write(str(os.getpid()))
# (tag, scenario, sets, rounds, engines)
A=[('s2-one-booker','s2',{}, 5,['old','new','pg']),
   ('s2-four-bookers','s2',{'bookers':'4'},5,['old','new','pg']),
   ('s3-l200-idx','s3',{'loans':'200','indexed':'1'},5,['old','new']),
   ('s3-l200-unidx','s3',{'loans':'200','indexed':'0'},5,['old','new']),
   ('s3-l1000-idx','s3',{'loans':'1000','indexed':'1'},5,['old','new']),
   ('s3-l1000-unidx','s3',{'loans':'1000','indexed':'0'},5,['old','new']),
   ('s3-l10000-idx','s3',{'loans':'10000','indexed':'1'},5,['old','new']),
   ('s3-l10000-unidx','s3',{'loans':'10000','indexed':'0'},5,['old','new']),
   ('s1-bars252','s1',{'bars':'252'},5,['old','new']),
   ('s1-bars1008','s1',{'bars':'1008'},5,['old','new']),
   ('s1-bars10080','s1',{'bars':'10080'},5,['old','new']),
   ('s1-bars60480','s1',{'bars':'60480'},5,['old','new']),
   ('s4-day1','s4',{'arm':'off'},5,['old','new']),
   ('s0-one-trader','s0',{},3,['old','new']),
   ('s5-one-terminal','s5',{'terminals':'1'},3,['old','new'])]
def st(s):
    l=time.strftime('%FT%TZ',time.gmtime())+' '+s
    open(R+'/status','w').write(l+'\n'); open(R+'/timeline','a').write(l+'\n')
def sh(*a): return subprocess.run(list(a),capture_output=True,text=True,check=True).stdout.strip()
def quiet():
    while True:
        b=subprocess.run(["pgrep","-f","cc1plus|cmake --build|ctest|kds_tests|cargo build|rustc"],capture_output=True,text=True).stdout.split()
        def snap():
            v=list(map(int,open('/proc/stat').readline().split()[1:])); return sum(v),v[3]+v[4]
        t0,i0=snap(); time.sleep(3); t1,i1=snap(); busy=100*(1-(i1-i0)/max(1,t1-t0))
        if not b and busy<=8: return busy
        st(f'gate busy={busy:.1f} builds={len(b)}'); time.sleep(5)
def cell(rnd,name,sc,sets,eng):
    tag=f'{name}-{eng}'; out=f'{R}/json/r{rnd}-{tag}.json'
    if os.path.exists(out): return
    busy=quiet()
    open(out[:-5]+'.host.txt','w').write(f'{time.strftime("%FT%TZ",time.gmtime())}\n{open("/proc/loadavg").read()}busy_pct {busy:.1f}\n')
    kpid=None
    if eng!='pg':
        d=R+'/work'
        try:
            o=open(d+'/pid').read().strip()
            if o and os.path.exists('/proc/'+o): subprocess.run(['kill',o]); time.sleep(1)
        except OSError: pass
        kpid=sh(SRV,'kds-up',R+'/bin/kds_'+eng,d,str(KP),'group',SC)
        ea=['--engine','kds','--kds',f'127.0.0.1:{KP}','--kds-durability','group']; cpu=f'pid:{kpid}'
    else:
        subprocess.run([SRV,'pg-down'],capture_output=True)
        v=sh(SRV,'pg-up',str(PP)); sh(SRV,'pin','eq-pg',SC)
        open(f'{R}/json/r{rnd}-pg-version.txt','w').write(v+'\n')
        ea=['--engine','pg','--pg',f'host=127.0.0.1 port={PP} user=postgres dbname=bench']; cpu='cgroup:'+sh(SRV,'cgroup','eq-pg')
    args=['taskset','-c',HC,R+'/bin/eqbench']+ea+['--scenario',sc,'--seed','1','--server-cpu',cpu,'--status',R+'/status.cell','--json',out+'.part']
    for k,v in sets.items(): args+=['--set',f'{k}={v}']
    st('cell '+tag+f' r{rnd}'); t0=time.time()
    with open(out[:-5]+'.stderr','w') as e: rc=subprocess.run(args,stdout=subprocess.DEVNULL,stderr=e).returncode
    if kpid:
        subprocess.run(['kill',kpid])
        for _ in range(100):
            if not os.path.exists('/proc/'+kpid): break
            time.sleep(.1)
        else: subprocess.run(['kill','-9',kpid])
        subprocess.run(['cp',R+'/work/data/kds.log',out[:-5]+'.serverlog'],stderr=subprocess.DEVNULL)
    open(out[:-5]+'.rc','w').write(f'{rc} {time.time()-t0:.1f}s\n')
    if os.path.exists(out+'.part'): os.rename(out+'.part',out)
    else: json.dump({'failed':True,'rc':rc},open(out,'w'))
for rnd in range(1,6):
    for name,sc,sets,nr,engs in A:
        if rnd>nr: continue
        order=['old','new'] if rnd%2==1 else ['new','old']
        for e in order+[x for x in engs if x=='pg']: cell(rnd,name,sc,sets,e)
subprocess.run([SRV,'pg-down'],capture_output=True)
st('ALL DONE'); open(R+'/done','w').write('')
