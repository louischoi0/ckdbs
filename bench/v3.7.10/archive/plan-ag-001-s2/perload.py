import re,collections,statistics as st,sys
pairs=int(sys.argv[2]) if len(sys.argv)>2 else 3
d=collections.OrderedDict();lab=None
for l in open(sys.argv[1]):
    m=re.match(r'  (\S.*)',l)
    if m and not re.match(r'  (old|new) ',l): lab=m[1].strip()
    m=re.search(r'p50 (\S+) %  p99 (\S+) %',l)
    if m and 'pair' in l: d.setdefault(lab,[]).append((float(m[1]),float(m[2])))
allm=collections.defaultdict(list)
for k,v in d.items():
    L=[v[i:i+pairs] for i in range(0,len(v),pairs)]
    out=[]
    for i,x in enumerate(L):
        m=st.median(a for a,_ in x); out.append(f"{m:+.1f}"+("*" if min(a for a,_ in x)>=5 else "")+("^" if min(b for _,b in x)>=5 else ""))
    print(f"{k:50.50s}",*out)
