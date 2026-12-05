import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def load(rep):
    return json.load(open(B+rep+'/collect.json')), json.load(open(B+rep+'/driver.json'))
def stmts(c):
    s={r[0]:r for r in c['engine_start']['statement_stats']}
    out=[]
    for r in c['engine_end']['statement_stats']:
        b=s.get(r[0],[r[0]]+[0]*8)
        out.append([r[0]]+[ ((r[i] or 0)-(b[i] or 0)) if i!=4 else r[i] for i in range(1,9)])
    return out
def meta(c):
    s={(r[0],r[1]):r[2] for r in c['engine_start']['meta']}
    e={(r[0],r[1]):r[2] for r in c['engine_end']['meta']}
    return s,e
if __name__=='__main__':
  for rep in sys.argv[1:]:
    c,d=load(rep)
    os_s,os_e=c['os_start'],c['os_end']
    cpu={k:(os_e['cpu'][k]-os_s['cpu'][k])/1e6 for k in ['usage_usec','user_usec','system_usec']}
    pe=list(os_e['procs'].values())[0]; ps=list(os_s['procs'].values())[0]
    tx=d['tx']; term=sum(tx[k]['commits'] for k in ['new_order','payment','order_status','stock_level'])
    print(rep,'cpu',cpu,'vol',pe['vol']-ps['vol'],'invol',pe['invol']-ps['invol'],'runq_s',(pe['runq_ns']-ps['runq_ns'])/1e9,'term',term,'cpu/term us',cpu['usage_usec']/term*1e6,'cycle ms',16*600/term*1e3)
    st=stmts(c)
    st.sort(key=lambda r:-r[8])
    tot=sum(r[8] for r in st)/1e6; print(' sum cpu_us',tot,'sum total_us',sum(r[3] for r in st)/1e6,'calls',sum(r[1] for r in st))
    for r in st[:40]:
        if r[1]>0: print('  %-95s calls=%9d refused=%6d mean=%8.1f cpu=%7.1f cpu_s=%7.1f tot_s=%8.1f pages/c=%.1f'%(r[0][:95],r[1],r[2],r[3]/r[1],r[8]/r[1],r[8]/1e6,r[3]/1e6,r[6]/r[1]))
