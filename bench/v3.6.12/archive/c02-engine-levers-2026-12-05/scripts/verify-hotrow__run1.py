import sys; sys.path.insert(0,'.')
from m import avg
A={}
B=dict(no_hold=880.0,ex_hold=4500.0,pay2=260.0,wake=(15.0,90.0))
G=dict(group=True,sync=1500.0,no_hold=850.0,ex_hold=4500.0,pay1=40.0,pay2=230.0,wake=(15.0,90.0))
for cn,c in (('A',A),('B',B),('G',G)):
    for name,kw in (('base',{}),('setaside x1.41',dict(commit_scale=1.41)),('DW ordered (their L1 static)',dict(order='DW')),('AON head claim',dict(order='AON')),('dynamic',dict(dynamic=True,retry_cost=40.0)),('wake_one',dict(wake_one=True))):
        k=dict(c); k.update(kw); r=avg(**k)
        print(cn,'%-30s'%name,{x:r[x] for x in ('cycle_ms','W_ms_per_pay','W_waits_per_pay','D_us_per_pay','D_us_per_no','holdW_us','lock_ms_per_txn')})
