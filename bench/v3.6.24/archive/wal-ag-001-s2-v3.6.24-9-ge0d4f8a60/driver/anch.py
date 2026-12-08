import sys,re
# anch.py kdb.log skip_s span_s -> anchors in [t0+skip, t0+span]
L=[l for l in open(sys.argv[1]) if 'anchor published' in l]
first=int(open(sys.argv[1]).readline().split()[0])
lo=first+float(sys.argv[2]); hi=first+float(sys.argv[3])
print(sum(1 for l in L if lo<=int(l.split()[0])<=hi), "of", len(L), "total")
