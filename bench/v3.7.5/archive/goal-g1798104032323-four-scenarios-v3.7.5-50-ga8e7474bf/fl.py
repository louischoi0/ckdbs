# mean device flush ms and flush count per second, inside a checkpoint run against between runs
import sys,re
src=open('attrib.py').read().replace("    E=np.array([x for","    fm=d[:,9]/np.maximum(d[:,8],1); q=~st\n    for nm,kk in (('inside',ck&q),('between',~ck&q)): print(c,nm,'quiet secs',kk.sum(),'median flush ms %.3f'%np.median(fm[kk]),'flushes/s %.0f'%np.median(d[kk,8]),'write MB/s %.0f'%np.median(d[kk,6]/2048))\n    E=np.array([x for",1)
src=src.split("    near=np.zeros")[0]
exec(src)
