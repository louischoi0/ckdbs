import json,sys,collections
from statistics import mean
for f in sys.argv[1:]:
    R=json.load(open(f)); print(f.split('/')[-1])
    for a in dict.fromkeys(r['arm'] for r in R):
        r=[x for x in R if x['arm']==a and x['kind']=='light']
        ev=[(t,u) for x in r for t,u in x['slow_at_s_us']]
        big=[]  # stalls: slow calls over 3 ms, grouped within 10 ms
        n=0; per=[]; hist=collections.Counter()
        for x in r:
            last=-1;c=0
            for t,u in x['slow_at_s_us']:
                if u<3000: continue
                if t-last>0.012: c+=1; hist[round((t%1)*10)%10]+=1; big.append((round(t,2),u))
                last=t
            per.append(c)
        print(f"  {a:8} cells {len(r)} slow>1.4ms/cell {len(ev)/len(r):.1f} >3ms {sum(u>3000 for _,u in ev)/len(r):.2f} stalls/cell {mean(per):.2f} {sorted(per)} by tenth of second {[hist[i] for i in range(10)]}")
        sec=collections.Counter(int(t) for t,u in ev if u>3000); print('       by second',[sec[i] for i in range(6)], 'dirty kb',round(mean(int(x['dirty_writeback_kb'][0]) for x in r)),'wrote MB',round(mean(x['write_mb'] for x in r),2),'read MB',round(mean(x['read_mb'] for x in r),1))
