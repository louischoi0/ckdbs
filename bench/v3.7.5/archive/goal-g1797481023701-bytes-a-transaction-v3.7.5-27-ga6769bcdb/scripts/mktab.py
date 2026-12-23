import json,glob,re,subprocess,sys
rows=[]
for l in open('cells.txt'):
    if 'extents' in l: continue
    m=re.search(r'(/home\S*dpa-runs/\S+)',l)
    if not m: continue
    k=l.split()[0]; rd=m.group(1); rep=[x for x in glob.glob(rd+'/DBC*/rep*/') if 'discard' not in x][0]
    dr=json.load(open(rep+'driver.json')); pr=re.search(r'"syncs": ?(\d+)',json.dumps(json.load(open(glob.glob(rd+'/DBC*/case.json')[0]))))
    try: c=json.loads(subprocess.run([sys.executable,'cells.py',rd],capture_output=True,text=True).stdout.splitlines()[-1])
    except Exception as e: c={}
    t=dr['tx']; sp=c.get('spans',{}); g=lambda a:(sp.get(a) or {}).get('us_per_commit','-')
    f=lambda q:' / '.join(str(round(t[x].get(q) or 0,1)) for x in ('new_order','payment','order_status','delivery','stock_level'))
    q9='p999_ms' if 'p999_ms' in t['new_order'] else 'p99_9_ms'
    rows.append((k,rd[-21:-6],dr['rampup_s'],dr['measure_s'],pr and int(pr.group(1)),round(dr['throughput']['nopm']),(c.get('waits_us_per_tx') or {}).get('commit.wal_flush','-'),g('w3_sync_wait'),g('w4_sync'),g('w4_beside_data'),f('p50_ms'),f('p99_ms'),f(q9),sum(dr['aborts'].values()),dr['failed'],'ok' if all(x['ok'] for x in c.get('checks',[{'ok':0}])) else '?'))
print('| Cell | Start | s | Probe | NOPM | Flush wait | `w3` | `w4` | `w4` beside data | p50 | p99 | p99.9 | Aborts | Failed | Checks |\n|'+'---|'*15)
for r in rows: print(f"| {r[0]} | {r[1]} | {r[2]}+{r[3]} | {r[4]:,} | {r[5]:,} | "+' | '.join(map(str,r[6:]))+' |')
