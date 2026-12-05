import json,glob,sys
fs=sorted(glob.glob('/home/ukjin/workspaces/db-perf-archive/cases/DBC-C02-ICR-PGS-0004/r*/case.json'))
print(fs)
c=json.load(open(fs[-1]))
print(list(c.keys()))
def find(o,path=''):
    if isinstance(o,dict):
        for k,v in o.items():
            if k in ('name',) and isinstance(v,str) and any(s in v for s in ('wal_','checkpoint','synchronous_commit','full_page','fsync','shared_buffers','commit_delay','commit_siblings','bgwriter','max_wal','min_wal')):
                print(path, v, '=', o.get('setting'), o.get('unit'), o.get('source'))
            find(v,path+'/'+k)
    elif isinstance(o,list):
        for i,v in enumerate(o[:5000]): find(v,path)
find(c)
