import re,collections,statistics as st,sys
d=collections.OrderedDict();lab=None;eq=set()
for l in open(sys.argv[1]):
    m=re.match(r'  (\S.*)',l)
    if m and not re.match(r'  (old|new) ',l): lab=m[1].strip()
    if 'replies equal' in l: eq.add(l.split(':')[1].strip())
    m=re.search(r'pair.*old (\S+) / (\S+) / (\S+)   new (\S+) / (\S+) / (\S+) us.*p50 (\S+) %  p99 (\S+) %',l)
    if m: d.setdefault(lab,[]).append(list(map(float,m.groups())))
print("equal:",eq)
for k,v in d.items():
    c=list(zip(*v)); print(f"| {k} | {st.median(c[1]):,.1f} ({st.median(c[2]):,.1f}) | {st.median(c[4]):,.1f} ({st.median(c[5]):,.1f}) | {st.median(c[6]):+.1f} % ({min(c[6]):+.1f} to {max(c[6]):+.1f}) | {st.median(c[7]):+.1f} % ({min(c[7]):+.1f} to {max(c[7]):+.1f}) |")
