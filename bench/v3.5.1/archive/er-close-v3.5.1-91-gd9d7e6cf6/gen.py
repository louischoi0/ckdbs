import sys,statistics as S
sys.path.insert(0,'/home/ukjin/er-close-run')
from an import load,row,phases,verdict
def md_cell_phases(c,phs,pg=True,title=None):
    O=load(c,'old'); N=load(c,'new'); P=load(c,'pg')
    print(f'| phase | arm | ops | p0 | p25 | p50 | p95 | p99 | mean | rate /s (derived) | srv CPU us/op | spread of round means |')
    print('|---|---|---|---|---|---|---|---|---|---|---|---|')
    for ph in phs:
        ro,rn,rp=row(O,ph),row(N,ph),row(P,ph)
        for nm,x in (('OLD',ro),('NEW',rn),('PostgreSQL',rp)):
            if not x: continue
            cpu='-' if x['cpu'] is None else f"{x['cpu']:.1f}"
            print(f"| {ph} | {nm} | {x['ops']:.0f} | {x['p0']:.1f} | {x['p25']:.1f} | {x['p50']:.1f} | {x['p95']:.1f} | {x['p99']:.1f} | {x['mean']:.1f} | {1e6/x['mean']:,.0f} | {cpu} | {x['spread']*100:.0f}% |")
def md_delta(cells,phs_by_cell,label=lambda c,p:f'{c} / {p}'):
    print('| cell / phase | OLD mean (us) | NEW mean (us) | NEW/OLD | OLD p50 | NEW p50 | NEW/OLD p50 | noise floor (larger spread) | verdict |')
    print('|---|---|---|---|---|---|---|---|---|')
    for c in cells:
        O=load(c,'old'); N=load(c,'new')
        for ph in phs_by_cell(c):
            o,n=row(O,ph),row(N,ph)
            d,fl,v=verdict(o,n)
            print(f"| {label(c,ph)} | {o['mean']:.1f} | {n['mean']:.1f} | {n['mean']/o['mean']:.3f} | {o['p50']:.1f} | {n['p50']:.1f} | {n['p50']/o['p50']:.3f} | {fl*100:.0f}% | {v} |")
which=sys.argv[1]
if which=='s2':
    for c in ('s2-one-booker','s2-four-bookers','s2m-one-booker','s2m-four-bookers'):
        print(f'\n**{c}**\n'); md_cell_phases(c,['customer-statement','booking','manifest-scan','voyage-rollup'])
elif which=='s3':
    md_delta(['s3-l200-idx','s3-l200-unidx','s3-l1000-idx','s3-l1000-unidx','s3-l10000-idx','s3-l10000-unidx'],lambda c:['join-loan-user','join-no-literal','exists-correlated','pk-user','loans-by-user','count-by-user','overdue'])
elif which=='s1':
    md_delta(['s1-bars252','s1-bars1008','s1-bars10080','s1-bars60480'],lambda c:['backtest-read','compare-all','read-join-point','read-join-exists','qps-cross-join-warm','qps-point-join-warm','join-conn-1','join-conn-8','read-bar-lookup','agg-global','write-batch-1'])
elif which=='s4':
    md_delta(['s4-day1'],lambda c:['open','board','tape200','tape1k','tape10k','pk','close'])
elif which=='s0s5':
    md_delta(['s0-one-trader'],lambda c:['load-accounts','txn','trade-insert','account-update','profit-scan','profit-insert'])
    md_delta(['s5-one-terminal'],lambda c:['new-order','payment','order-status','delivery','stock-level','mix'])
