import importlib.util,sys,io,contextlib
spec=importlib.util.spec_from_file_location('pkg','/tmp/claude-1000/s/400469866438/scratchpad/compose/pkg.py')
m=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()): spec.loader.exec_module(m)
T0=m.T0
for eps,epsd in ((1.0,0.28),(2.2,1.0)):
    pt=m.passthrough(eps,epsd)
    h=[(m.hot1(0.30,0.08,eps,epsd),0.08),(m.hot1(0.50,0.10,eps,epsd),0.10),(m.hot1(0.70,0.05,eps,epsd),0.05)]
    nd=[(0.18,0.04+0+0+0.005),(0.31,0.08+0.02+0.03+0.0175),(0.435,0.12+0.04+0.06+0.03)]
    for i,case in enumerate(('low','mid','high')):
        lo,hi=0.0,3.0
        for _ in range(60):
            d=(lo+hi)/2
            T=m.solve(dC=d/pt,dE=nd[i][1],dL=min(nd[i][0],m.L0),mw=h[i][0],dd=h[i][1],eps=eps,epsd=epsd)
            if T>T0/1.4: lo=d
            else: hi=d
        T_nodev=m.solve(dC=0,dE=nd[i][1],dL=min(nd[i][0],m.L0),mw=h[i][0],dd=h[i][1],eps=eps,epsd=epsd)
        print('eps %.1f non-device levers at %s: gain without any device term %+.1f%%; device net term needed for +40%%: %.2f ms (direct commit-wait cut %.2f ms of 2.51)'%(eps,case,(T0/T_nodev-1)*100,d,d/pt))
    # B without HOT-1: device needed
    for i,(lat,oth) in enumerate(((0.15,0.005),(0.275/pt,0.0275),(0.40/pt,0.05))):
        T_nodev=m.solve(dE=oth+max(0,lat-m.L0),dL=min(lat,m.L0),eps=eps,epsd=epsd)
        lo,hi=0.0,4.0
        for _ in range(60):
            d=(lo+hi)/2
            T=m.solve(dC=d/pt,dE=oth+max(0,lat-m.L0),dL=min(lat,m.L0),eps=eps,epsd=epsd)
            if T>T0/1.4: lo=d
            else: hi=d
        print('   B (no HOT-1) case %d: without device %+.1f%%; device needed %.2f ms'%(i,(T0/T_nodev-1)*100,d))
