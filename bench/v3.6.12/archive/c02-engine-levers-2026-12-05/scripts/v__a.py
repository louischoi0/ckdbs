import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(base+rep+'/collect.json'))
    s,e=d['engine_start'],d['engine_end']
    ms={(r[0],r[1]):r[2] for r in s['meta']}
    me={(r[0],r[1]):r[2] for r in e['meta']}
    def delta(sec,f):
        try: return float(me[(sec,f)])-float(ms[(sec,f)])
        except Exception as ex: return None
    print('=====',rep, 'window_ns',d['window_ns'])
    if rep=='rep1':
        print(json.dumps(d['os_start']['disk'])[:1500])
        secs=sorted(set(k[0] for k in me))
        print(secs)
    print('core start/end', [ (k,ms[k],me[k]) for k in me if k[1]=='core'])
    def find(name):
        return [(k,ms.get(k),me[k]) for k in me if name in k[1]]
    for name in ['append_lsn','wal_rolls','roll_body','checkpoint_pages_written','fetch_image','data_syncs','syncs_writer','packed','dirty_queued','pages_allocated','mean_group_batch','commits']:
        for k,a,b in find(name):
            try: dl=float(b)-float(a)
            except: dl=None
            print('  ',k,a,b,dl)
    # disk
    ds,de=d['os_start']['disk'],d['os_end']['disk']
    print('disk type',type(ds))
    if isinstance(ds,dict):
        for k in ds:
            if isinstance(ds[k],dict):
                print(k,{f:(de[k][f]-ds[k][f]) if isinstance(ds[k][f],(int,float)) else ds[k][f] for f in ds[k]})
            else:
                print(k, ds[k], de[k])
    elif isinstance(ds,list):
        for a,b in zip(ds,de): print(a,b)
    ck_s=s['checkpoints']; ck_e=e['checkpoints']
    print('ckpt rows start/end',len(ck_s),len(ck_e))
    if rep=='rep1':
        print(ck_e[:2]); print(ck_e[-2:])
