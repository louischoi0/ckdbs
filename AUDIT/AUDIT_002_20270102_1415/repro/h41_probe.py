import sys
from h41_srv import *
s=Srv('probe',port=27199); c=s.c()
def q(x):
    r,t,e=c.fetch(x); print('>',x[:220],'\n    ',('ERR '+str(e)) if e else (t,r[:12]))
for x in sys.stdin.read().split('\n'):
    if x.strip(): q(x)
s.stop(); s.clean()
