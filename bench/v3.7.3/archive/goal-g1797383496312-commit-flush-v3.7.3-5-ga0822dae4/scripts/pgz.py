import random,zlib,collections,struct,sys
f=open(sys.argv[1],'rb'); f.seek(0,2); n=f.tell()//8192; random.seed(1)
T=collections.defaultdict(lambda:[0,0,0,0,0])
def packed(p):
    nz=sum(1 for i in range(0,8192,8) if p[i:i+8]!=b'\0'*8); return 128+nz+sum(1 for b in p if b)
def lz(p): # greedy LZ4-size estimate
    h={};i=0;lit=0;out=0
    while i<len(p)-4:
        k=p[i:i+4];j=h.get(k);h[k]=i
        if j is not None:
            m=4
            while i+m<len(p) and p[j+m]==p[i+m] and m<2000: m+=1
            out+=3+lit+(lit>=15)+((m-4)>=15)+((m-4)//255); i+=m; lit=0
        else: lit+=1;i+=1
    return out+lit+4
for _ in range(1500):
    f.seek(random.randrange(n)*8192); p=f.read(8192)
    t=p[0]|p[1]<<8
    if not any(p): continue
    a=T[p[0:2].hex()+' '+p[2:4].hex()]; a[0]+=1;a[1]+=packed(p);a[2]+=lz(p);a[3]+=len(zlib.compress(p,1)); 
for k,a in sorted(T.items(),key=lambda x:-x[1][0])[:12]: print(k,a[0],'packed %.0f lz4~%.0f zlib1 %.0f'%tuple(x/a[0] for x in a[1:4]))
