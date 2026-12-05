import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def n(x): return x or 0
keys=['CALL oc_','SELECT i_price','SELECT w_name','SELECT c_discount','SELECT c_balance','SELECT c_key FROM oc_customer WHERE c_d_key','SELECT no_key','DELETE FROM oc_new_order','SELECT SUM(ol_amount)','SELECT o_c_key','UPDATE oc_orders SET','UPDATE oc_order_line SET','UPDATE oc_customer SET c_balance = c_balance +','SELECT o_key, o_entry_d','SELECT COUNT(DISTINCT','SELECT d_name','BEGIN','COMMIT','UPDATE oc_district SET d_next','UPDATE oc_stock','SELECT s_quantity','INSERT INTO oc_order_line','INSERT INTO oc_orders','INSERT INTO oc_new_order','ROLLBACK']
out={}
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    c=json.load(open(base+rep+'/collect.json'))
    a={r[0]:r for r in c['engine_start']['statement_stats']}
    tot_cpu=0; tot_calls=0
    for r in c['engine_end']['statement_stats']:
        p=a.get(r[0],[0]*9)
        calls=n(r[1])-n(p[1]); 
        if calls<=0: continue
        cpu=n(r[8])-n(p[8]); tu=n(r[3])-n(p[3])
        tot_cpu+=cpu; tot_calls+=calls
        for k in keys:
            if r[0].startswith(k):
                out.setdefault(k,{})[rep]=(calls,cpu/calls,tu/calls,cpu/1e6)
    out.setdefault('~TOTAL',{})[rep]=(tot_calls,tot_cpu/tot_calls,0,tot_cpu/1e6)
for k in keys+['~TOTAL']:
    print(k[:44].ljust(44), ' | '.join(f"{v[0]:8d} cpu={v[1]:7.1f} mean={v[2]:7.1f} tot={v[3]:6.1f}s" for rep,v in out.get(k,{}).items()))
