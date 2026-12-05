import json,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def phases(tps,thr=3800):
    n=len(tps); sm=[sorted(tps[max(0,i-1):i+2])[len(tps[max(0,i-1):i+2])//2] for i in range(n)]
    runs=[];cur=None
    for i,v in enumerate(sm):
        f=v>=thr
        if cur is None or cur[0]!=f:
            cur=[f,i,i]; runs.append(cur)
        cur[2]=i
    return [(f,a,b) for f,a,b in runs]
def corr(x,y):
    mx=st.mean(x);my=st.mean(y)
    return sum((a-mx)*(b-my) for a,b in zip(x,y))/((sum((a-mx)**2 for a in x)*sum((b-my)**2 for b in y))**.5)
allf=[]
for r in ['rep1','rep2','rep3']:
    d=json.load(open(B+r+'/driver.json')); tps=d['series']['tps_1s']
    ph=phases(tps)[1:-1]
    for i,(f,a,b) in enumerate(ph):
        if f and i>0 and i<len(ph)-1:
            prev=ph[i-1]; allf.append((b-a+1,st.mean(tps[a:b+1]),tps[a:b+1],prev[2]-prev[1]+1,st.mean(tps[prev[1]:prev[2]+1])))
print('fast phases',len(allf),'dur mean %.2f cv %.2f'%(st.mean(x[0] for x in allf),st.pstdev([x[0] for x in allf])/st.mean(x[0] for x in allf)))
print('corr(duration, mean tps in phase) = %.2f'%corr([x[0] for x in allf],[x[1] for x in allf]))
print('corr(fast duration, preceding slow duration) = %.2f ; corr(fast duration, preceding slow mean tps) = %.2f'%(corr([x[0] for x in allf],[x[3] for x in allf]),corr([x[0] for x in allf],[x[4] for x in allf])))
for D in (0,60,84,95,105,120):
    ex=[sum(max(0,t*21.2e-3+39.5-D) for t in x[2]) for x in allf]
    print('  D=%3d MB/s: excess MB per fast phase mean %.0f cv %.2f'%(D,st.mean(ex),st.pstdev(ex)/st.mean(ex)))
# tx count cv
tx=[sum(x[2]) for x in allf]; print('tx per fast phase mean %.0f cv %.2f'%(st.mean(tx),st.pstdev(tx)/st.mean(tx)))
# distribution of durations
import collections
print('fast durations',sorted(collections.Counter(x[0] for x in allf).items()))
print('slow durations',sorted(collections.Counter(x[3] for x in allf).items()))
