# Closed-loop model of C02 (rep1 = the median-NOPM rep), CLA composition step. Read-only arithmetic.
T0=5.2525; pP=817858/1827702; pNO=857567/1827702
Ww0=2.515; Wd0=0.2943           # ms a Payment (warehouse), ms a terminal txn (district)
C0=2.51                          # commit wait a terminal txn (2.45-2.57)
L0=0.25                          # latch wait part of E (0.19-0.30)
E0=T0-C0-pP*Ww0-Wd0-L0           # everything else
XP0=817858/600.0; X0=1827702/600.0
def solve(dC=0,dE=0,dL=0,mw=1.0,dd=0.0,eps=1.0,epsd=0.28,epsL=0.32,rho0=None):
    T=T0
    for _ in range(200):
        x=T0/T
        f=1.0
        if rho0 is not None:      # M/G/1-type blow-up variant
            rho=min(0.999,rho0*x*(mw if mw<1 else 1)); f=(1-rho0)/(1-rho) if mw>=1 else 1.0
        Tn=(E0-dE)+(C0-dC)+pP*Ww0*mw*x**eps*f+(Wd0+dd)*x**epsd+max(0,L0-dL)*x**epsL
        T=0.5*T+0.5*Tn
    return T
pt0=None
def passthrough(eps,epsd=0.28):
    d=0.01; return (T0-solve(dC=d,eps=eps,epsd=epsd))/d
for eps,epsd in ((1.0,0.28),(2.2,1.0)):
    print('eps',eps,'pass-through of a direct cut today %.3f'%passthrough(eps,epsd))
# set-aside check: dC=+1.186 (measured), measured dE=-0.12
for eps,epsd in ((1.0,0.28),(2.2,1.0)):
    print(' set-aside check eps',eps,'T pred (commit only) %.3f, with measured dE -0.12: %.3f ; measured 6.146'%(solve(dC=-1.186,eps=eps,epsd=epsd),solve(dC=-1.186,dE=0.12,eps=eps,epsd=epsd)))
def hot1(target,dd,eps,epsd):
    lo,hi=0.0,1.0
    for _ in range(60):
        m=(lo+hi)/2
        cut=T0-solve(mw=m,dd=dd,eps=eps,epsd=epsd)
        if cut>target: lo=m
        else: hi=m
    return m
def gain(T): return (T0/T-1)*100
def run(eps,epsd,label):
    pt=passthrough(eps,epsd)
    mlo=hot1(0.30,0.20,eps,epsd); mhi=hot1(0.70,0.05,eps,epsd); mmid=hot1(0.50,0.125,eps,epsd)
    print('==',label,'pt0 %.3f ; HOT-1 warehouse wait a Payment at today rate: low-case %.2f ms, mid %.2f, high-case %.2f ms (today 2.515)'%(pt,mlo*Ww0,mmid*Ww0,mhi*Ww0))
    # groups: (name, kind N|D|L(latch direct), low, mid, high)
    def pkg(name,groups,h1=None):
        out=[]
        for i,case in enumerate(('low','mid','high')):
            dC=dE=dL=0.0
            for g,kind,vals in groups:
                v=vals[i]
                if kind=='NC': dC+=v/pt
                elif kind=='NE': dE+=v/pt
                elif kind=='DE': dE+=v
                elif kind=='DL': dL+=min(v,L0); dE+=max(0,v-L0)
                elif kind=='NL': dL+=min(v/pt,L0); dE+=max(0,v/pt-L0)
            kw=dict(dC=dC,dE=dE,dL=dL,eps=eps,epsd=epsd)
            if h1: kw.update(mw=(mlo,mmid,mhi)[i],dd=(0.20,0.125,0.05)[i])
            T=solve(**kw); x=T0/T
            ww=Ww0*(kw.get('mw',1.0))*x**eps
            out.append((case,T,gain(T),XP0*x,ww,dC,dE+dL))
        print(' ',name)
        for case,T,g,xp,ww,dC,dEL in out:
            Hr=(240,380) if h1 else (477,669)
            print('    %-4s T %.3f ms cut %.3f  NOPM %+.1f%% (%.0f)  X_P %.0f/s  rho_w %.2f-%.2f  W_w %.2f ms/Payment  deliveries queued %.0f/s  [dC %.2f dE+dL %.2f]'%(case,T,T0-T,g,85756.7*(1+g/100),xp,xp*Hr[0]/1e6,xp*Hr[1]/1e6,ww,127.4*(1+g/100),dC,dEL))
        return out
    A=[('CKPT-1','NC',(0.10,0.475,0.85)),('LOGLVL','DE',(0.005,0.0175,0.03))]
    pkg('A settings: CKPT-1 + log_level',A)
    B=[('device bytes CKPT-1+BODY-1+SPLIT-1 (cap 1.19)','NC',(0.10,0.645,1.19)),('LOGLVL','DE',(0.005,0.0175,0.03)),
       ('LATCH-1+WINDOW-1 low direct','DL',(0.15,0,0)),('LATCH-1+WINDOW-1 mid/high net','NL',(0,0.275,0.40)),('DLV-3','DE',(0,0.01,0.02))]
    pkg('B = A + local code: BODY-1, SPLIT-1, LATCH-1, WINDOW-1, HOT-6, DLV-3',B)
    Cg=[('device (adds CKPT-2, CKPT-3, LOG-1; cap 1.19)','NC',(0.10,0.645,1.19)),('LOGLVL','DE',(0.005,0.0175,0.03)),
       ('latch area direct (LATCH-1,WINDOW-1,FRAME-1,WINDOW-2,LOCKPART-1/HOT-3)','DL',(0.18,0.31,0.435)),
       ('HOT-2','DE',(0.04,0.08,0.12)),('HOT-5','DE',(0,0.02,0.04)),('DLV-1|DLV-2 terminal term','DE',(0,0.03,0.06))]
    pkg('C = B + structural: HOT-1, HOT-2, HOT-3/LOCKPART-1, HOT-5, FRAME-1, WINDOW-2, CKPT-2, CKPT-3, LOG-1, DLV-1|DLV-2',Cg,h1=True)
    # C without any device gain beyond CKPT-1 low, and C with device at the model's PG-parity figure
    Cd=[('device at PG flush-interval parity (model 0.35)','NC',(0.35,0.35,0.35))]+Cg[1:]
    pkg('C with the device term fixed at 0.35 ms (sync interval 394 -> 330 us, the model reading of PostgreSQL parity)',Cd,h1=True)
    # standalone HOT-1 and what is needed for 3.75
    pkg('HOT-1 alone',[],h1=True)
    pkg('C minus HOT-1 (no hot-row lever)',Cg[:3]+[('HOT-2 standalone','DE',(0.04,0.12,0.20)),('HOT-5','DE',(0,0.04,0.08)),('DLV','DE',(0,0.03,0.06))])
run(1.0,0.28,'eps=1 (fits the four runs)')
run(2.2,1.0,'eps=2.2 (queue-model elasticity; sensitivity)')
# hot-row caps
print('caps: Payment rate bound 1/hold')
for H in (240,380,422,446,477,524,669):
    print('  hold %d us -> %.0f Payments/s -> NOPM %+.1f%%'%(H,1e6/H,(1e6/H/XP0-1)*100))
