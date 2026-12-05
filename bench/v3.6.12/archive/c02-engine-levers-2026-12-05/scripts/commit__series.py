import sys,json,statistics as st,math
sys.path.insert(0,'/tmp/claude-1000/s/400469866438/scratchpad/commit')
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/driver.json'))
    tps=d['series']['tps_1s']; n=len(tps); m=st.mean(tps); v=st.pvariance(tps)
    ac=[sum((tps[i]-m)*(tps[i+k]-m) for i in range(n-k))/((n-k)*v) for k in range(0,61)]
    print('==',rep,'mean',round(m),'sd',round(v**.5))
    print('  autocorr lag1..60:',' '.join('%d:%.2f'%(k,ac[k]) for k in (1,2,3,4,5,6,7,8,9,10,12,15,17,18,19,20,21,22,25,30,35,38,39,40,41,42,45,50,60)))
    # deciles
    s=sorted(tps); print('  deciles',[s[int(n*q/10)] for q in range(10)]+[s[-1]])
    # what throughput if every second were at p50 / p75 / p90
    print('  mean/p50 %.3f  p75/mean %.3f  p90/mean %.3f'%(m/s[n//2], s[3*n//4]/m, s[9*n//10]/m))
    # print series compactly in hundreds
    print('  series/100:',' '.join(str(x//100) for x in tps[:200]))
