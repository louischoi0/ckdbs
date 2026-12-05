import json,sys,statistics as st
sys.path.insert(0,'.')
from ev import load
for rep in sys.argv[1:]:
    d,w0,w1,cps,rolls,off,width=load(rep)
    tps=d['series']['tps_1s']
    rt=sorted(int(f['start_ns'])/1e9+off-w0 for f in rolls)
    act=json.load(open('sec_'+rep+'.json'))['act']
    half=[0]*600; roll=[0]*600; q1=[0]*600; q3=[0]*600
    for a,b in zip(rt,rt[1:]):
        for arr,frac in ((half,0.5),(q1,0.25),(q3,0.75)):
            h=a+frac*(b-a)
            if 0<=h<600: arr[int(h)]+=1
    for r in rt:
        if 0<=r<600: roll[int(r)]+=1
    def m(sel):
        v=[tps[i] for i in range(600) if sel(i)]
        return (len(v), round(st.mean(v)) if v else None)
    nc=lambda i: act[i]==0 and (i==0 or act[i-1]==0)
    print('==',rep)
    print('  no-ckpt seconds: all',m(nc))
    print('   with roll, no half',m(lambda i:nc(i) and roll[i]>0 and half[i]==0),' with half, no roll',m(lambda i:nc(i) and half[i]>0 and roll[i]==0),' both',m(lambda i:nc(i) and half[i]>0 and roll[i]>0),' neither',m(lambda i:nc(i) and half[i]==0 and roll[i]==0))
    print('   q1 only',m(lambda i:nc(i) and q1[i]>0 and half[i]==0 and roll[i]==0 and q3[i]==0),' q3 only',m(lambda i:nc(i) and q3[i]>0 and half[i]==0 and roll[i]==0 and q1[i]==0))
    # weighted mean of tps by event type (each event weights its second)
    for name,arr in (('roll',roll),('q1',q1),('half',half),('q3',q3)):
        num=sum(arr[i]*tps[i] for i in range(600) if nc(i)); den=sum(arr[i] for i in range(600) if nc(i))
        print('   event-weighted tps in the second of',name,round(num/den),'n',den)
