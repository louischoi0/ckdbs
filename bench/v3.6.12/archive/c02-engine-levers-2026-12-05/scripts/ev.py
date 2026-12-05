import json,sys,re,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def kv(line):
    return {m.group(1):m.group(2) for m in re.finditer(r'(\w+)=(\S+)',line)}
def load(rep):
    d=json.load(open(base+rep+'/driver.json'))
    w0=d['window']['start_unix_ns']/1e9; w1=d['window']['end_unix_ns']/1e9
    cps=[];rolls=[];lo=-1e18;hi=1e18
    for line in open('ev_'+rep+'.txt'):
        u=int(line.split()[0]); f=kv(line)
        end=int(f['end_ns'])/1e9
        # u <= off+end < u+1
        lo=max(lo,u-end); hi=min(hi,u+1-end)
        if '[checkpoint]' in line: cps.append(f)
        else: rolls.append(f)
    off=(lo+hi)/2
    return d,w0,w1,cps,rolls,off,(hi-lo)
if __name__=='__main__':
    for rep in sys.argv[1:]:
        d,w0,w1,cps,rolls,off,width=load(rep)
        print('==',rep,'offset width s',round(width,4),'n cp',len(cps),'rolls',len(rolls))
        tps=d['series']['tps_1s']
        # per-second checkpoint-active fraction
        act=[0.0]*600; rollc=[0]*600; hold=[0.0]*600
        cw=[]
        for f in cps:
            s=int(f['start_ns'])/1e9+off-w0; e=int(f['end_ns'])/1e9+off-w0
            if e<0 or s>600: continue
            cw.append((s,e,int(f['pages']),int(f['wall_us']),int(f['log_park_us']),int(f['data_park_us']),int(f['steps']),int(f['gate_parks'])))
            i=int(max(s,0))
            while i<min(e,600):
                a=max(s,i); b=min(e,i+1)
                if b>a and 0<=i<600: act[i]+=b-a
                i+=1
        for f in rolls:
            s=int(f['start_ns'])/1e9+off-w0
            if 0<=s<600:
                rollc[int(s)]+=1; hold[int(s)]+=int(f['hold_us'])/1e6
        print(' checkpoints in window',len(cw),'wall mean ms',round(st.mean(c[3] for c in cw)/1e3,1),'sum s',round(sum(c[3] for c in cw)/1e6,1),'pages mean',round(st.mean(c[2] for c in cw)),'log_park sum s',round(sum(c[4] for c in cw)/1e6,1),'data_park sum s',round(sum(c[5] for c in cw)/1e6,1),'steps mean',round(st.mean(c[6] for c in cw)),'gate_parks mean',round(st.mean(c[7] for c in cw)))
        walls=sorted(c[3]/1e3 for c in cw)
        print(' cp wall ms min/p50/p90/max',walls[0],walls[len(walls)//2],walls[int(len(walls)*.9)],walls[-1])
        # bucket seconds by checkpoint activity
        def stats(sel,label):
            v=[tps[i] for i in range(600) if sel(i)]
            if v: print(f'  {label:42s} n={len(v):4d} mean tps={st.mean(v):7.1f} p50={sorted(v)[len(v)//2]}')
        stats(lambda i:act[i]==0,'no checkpoint in second')
        stats(lambda i:0<act[i]<0.5,'checkpoint <0.5 s of second')
        stats(lambda i:act[i]>=0.5,'checkpoint >=0.5 s of second')
        stats(lambda i:act[i]==0 and rollc[i]==0,'no checkpoint, no roll')
        stats(lambda i:act[i]==0 and rollc[i]>0,'no checkpoint, roll')
        stats(lambda i:rollc[i]==0,'no roll')
        stats(lambda i:rollc[i]>0,'roll')
        tot_act=sum(act)
        print('  checkpoint-active seconds total',round(tot_act,1),'rolls',sum(rollc))
        # weighted: tps = a + b*act regression
        n=600; mx=sum(act)/n; my=sum(tps)/n
        b=sum((act[i]-mx)*(tps[i]-my) for i in range(n))/sum((act[i]-mx)**2 for i in range(n))
        a=my-b*mx
        print('  regression tps = %.0f + (%.0f) * active_fraction'%(a,b))
        # phase by 5 s
        ph=[[] for _ in range(5)]
        first=min(c[0] for c in cw if c[0]>=0)
        for i in range(600):
            ph[int((i-first)%5)].append(tps[i])
        print('  tps by second after checkpoint start (mod 5):',[round(st.mean(p)) for p in ph])
        json.dump({'act':act,'rollc':rollc,'tps':tps,'cw':cw},open('sec_'+rep+'.json','w'))
