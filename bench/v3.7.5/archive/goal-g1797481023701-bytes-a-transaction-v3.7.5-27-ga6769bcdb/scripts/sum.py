#!/usr/bin/env python3
"""usage: sum.py - per case: every arm's means and the base's rep range, NOPM, log bytes, waits and each type's p50/p99/p99.9; flags a mean past the base's spread."""
import json,re,glob,subprocess,sys,collections
T=('new_order','payment','order_status','delivery','stock_level'); by=collections.defaultdict(list)
for l in open('cells.txt'):
    m=re.search(r'(/home\S*dpa-runs/\S+)',l)
    if not m or l.startswith('census'): continue
    k=l.split()[0]; _,case,arm=k.split('-')
    rep=[x for x in glob.glob(m.group(1)+'/DBC*/rep*/') if 'discard' not in x][0]; dr=json.load(open(rep+'driver.json')); t=dr['tx']
    q9='p999_ms' if 'p999_ms' in t['new_order'] else 'p99_9_ms'
    c=json.loads(subprocess.run([sys.executable,'cells.py',m.group(1)],capture_output=True,text=True).stdout.splitlines()[-1])
    r={'NOPM':dr['throughput']['nopm']}
    if arm!='PG': r['log B/tx']=c['meta']['wal_append_lsn']/(c['tps']*c['window_s']); r['flush wait us']=c['waits_us_per_tx']['commit.wal_flush']
    r['device B/tx']=c['kb_commit']*1e3
    for q,f in (('p50','p50_ms'),('p99','p99_ms'),('p99.9',q9)):
        for x in T: r[f'{x} {q}']=t[x][f]
    by[case,arm].append(r)
mean=lambda v:sum(v)/len(v)
for case in ('C1','C2'):
    A=by[case,'A']
    for arm in ('B','BW','PG'):
        B=by.get((case,arm))
        if not B: continue
        print(f'\n{case} {arm} (n={len(B)}) against A (n={len(A)}): mean A | mean {arm} | delta | A spread | cells A | cells {arm}')
        for k in B[0]:
            if k not in A[0]: continue
            a=[r[k] for r in A]; b=[r[k] for r in B]; d=mean(b)-mean(a); s=max(a)-min(a)
            print(f"  {k:20s} {mean(a):10.1f} {mean(b):10.1f} {d:+9.1f} ({100*d/mean(a):+5.1f}%) {s:9.1f} {'PAST' if abs(d)>s else 'in  '}  {[round(x,1) for x in a]} {[round(x,1) for x in b]}")
