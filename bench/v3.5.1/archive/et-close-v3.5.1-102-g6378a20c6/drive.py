"""ET-S2 driver. One fresh server per run from a binary copy, META snapshots at phase boundaries.
usage: drive.py <tag> <binname> <dur> [extra conf ;-separated] [seconds]"""
import os,subprocess,sys,time,threading,json,glob,socket
sys.path.insert(0,'/home/ukjin/workspaces/ckdbs/.claude/worktrees/et-sync-only-what-was-written/tools')
import ckdbs_cli
R=os.environ['HOME']+'/bench-runs/et'; S2=R+'/s2'
KEYS=("wal_syncs","wal_append_lsn","wal_rolls","wal_segments_removed","wal_sync_segments","wal_sync_synced")
def meta(cli):
    rows,_=cli.rows("SELECT * FROM sys.meta"); f={r[1]:r[2] for r in rows or []}
    o={k:int(f[k]) for k in KEYS if k in f and f[k].lstrip('-').isdigit()}
    o['live']=1+o.get('wal_rolls',0)-o.get('wal_segments_removed',0); o['t']=time.time(); return o
def run_kds(tag,binname,dur,extra='',seconds=5,alone=2000,port=15795,pin='0-7',trace=False):
    out=f'{S2}/runs/{tag}'; subprocess.run(['rm','-rf',out]); d=out+'/work'; os.makedirs(d+'/data')
    open(d+'/kds.conf','w').write(f"data_file = {d}/data/kds.db\ncores = 1\nport = {port}\ndurability = {dur}\nlog_dir = {d}/data\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 65536\n"+(extra.replace(';','\n')+'\n' if extra else ''))
    cmd=(['strace','-f','--seccomp-bpf','-ttt','-o',out+'/strace.txt','-e','trace=fdatasync,fsync'] if trace else [])+[R+'/bin/'+binname,'--config',d+'/kds.conf']
    srv=subprocess.Popen(['taskset','-c',pin]+cmd,stdout=open(d+'/stdout.log','w'),stderr=subprocess.STDOUT)
    for _ in range(300):
        try: socket.create_connection(('127.0.0.1',port),1).close(); break
        except OSError: time.sleep(.2)
    cli=ckdbs_cli.ServerConnection('127.0.0.1',port,timeout=60.0)
    segs=[];snaps=[];stop=False;st=out+'/status'
    def poll():
        last=None
        while not stop:
            try: s=open(st).read().strip()
            except OSError: s=''
            t=time.time()
            if s!=last:
                last=s
                try: snaps.append((s,meta(cli)))
                except Exception as e: snaps.append((s,{'err':str(e)}))
            segs.append((t,len(glob.glob(d+'/data/kds.db.wal/wal-*.log'))))
            open(out+'/heartbeat','w').write(str(t)); time.sleep(0.005)
    th=threading.Thread(target=poll); th.start()
    args=['taskset','-c','8-23',R+'/bin/eqbench','--engine','kds','--kds',f'127.0.0.1:{port}','--kds-durability',dur,'--scenario','s5','--seed','1','--server-cpu',f'pid:{srv.pid}','--status',st,'--json',out+'/s5.json','--set','terminals=1','--set',f'alone={alone}','--set',f'seconds={seconds}']
    la0=open('/proc/loadavg').read().split()[0]
    t0=time.time(); rc=subprocess.run(args,stdout=subprocess.DEVNULL,stderr=open(out+'/eq.stderr','w')).returncode
    try: final=meta(cli)
    except Exception as e: final={'err':str(e)}
    stop=True; th.join(); la1=open('/proc/loadavg').read().split()[0]
    srv.terminate(); srv.wait()
    json.dump({'rc':rc,'wall':time.time()-t0,'snaps':snaps,'final':final,'segs':segs,'load':[la0,la1],'bin':binname,'dur':dur,'extra':extra},open(out+'/run.json','w'))
    open(out+'/done','w').write('1'); subprocess.run(['rm','-rf',d+'/data']); return rc
if __name__=='__main__':
    a=sys.argv[1:]
    print(run_kds(a[0],a[1],a[2],a[3] if len(a)>3 else '',int(a[4]) if len(a)>4 else 5))
