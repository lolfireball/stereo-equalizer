import numpy as np
LOWF=[40,60,100]; HIGHF=[7000,10000,14000]
MIDR=[100e3,68.1e3,47.5e3,32.4e3,23.2e3,16.2e3,11.5e3,8.06e3,5.62e3,3.83e3,2.87e3]
SHELF_R=[None,68.1e3,37.4e3,24.3e3,14.7e3,6.49e3]
MID_R=[None,17.8e3,7.5e3,4.64e3,3.01e3,2.21e3]
QR=[None,2.2e3,820.0]   # broad, middle, narrow

class Net:
    def __init__(s): s.R=[];s.C=[];s.S=[];s.O=[]
    def r(s,a,b,v): s.R.append((a,b,v))
    def c(s,a,b,v): s.C.append((a,b,v))
    def short(s,a,b): s.S.append((a,b))
    def op(s,p,m,o): s.O.append((p,m,o))
    def solve(s,w,inp,out):
        names=[]
        for t in s.R+s.C: names+=t[:2]
        for t in s.S: names+=t
        for t in s.O: names+=t
        names=[n for n in dict.fromkeys(names) if n not in ('0',inp)]
        idx={n:i for i,n in enumerate(names)}
        N=len(names); M=N+len(s.O)+len(s.S)
        A=np.zeros((M,M),complex); z=np.zeros(M,complex)
        def stamp(a,b,y):
            for p,q in ((a,b),(b,a)):
                if p in idx:
                    A[idx[p],idx[p]]+=y
                    if q in idx: A[idx[p],idx[q]]-=y
                    elif q==inp: z[idx[p]]+=y
        for a,b,v in s.R: stamp(a,b,1/v)
        for a,b,v in s.C: stamp(a,b,1j*w*v)
        k=N
        for p,m,o in s.O:
            A[idx[o],k]+=1
            for n,g in ((p,1),(m,-1)):
                if n in idx: A[k,idx[n]]+=g
                elif n==inp: z[k]-=g
            k+=1
        for a,b in s.S:
            for n,g in ((a,1),(b,-1)):
                if n in idx: A[k,idx[n]]+=g; A[idx[n],k]+=g
                elif n==inp: z[k]-=g
            k+=1
        return np.linalg.solve(A,z)[idx[out]]

def low(f,step):
    n=Net(); sel=['6','5','3'][f]
    n.r('in','A',82.5e3)
    n.c('in','n3',47e-9); n.c('in','n5',78e-9); n.c('in','n6',117e-9)
    n.r('n3','n5',1e6); n.r('n5','n6',1e6); n.short('n'+sel,'A')
    n.r('A','0',1e6)
    n.c('m','g',2.2e-6); n.r('g','0',1e6)
    n.r('o','m',82.5e3)
    n.c('o','f3',47e-9); n.c('o','f5',78e-9); n.c('o','f6',117e-9)
    n.r('f3','f5',1e6); n.r('f5','f6',1e6); n.short('f'+sel,'m')
    if step>0: n.r('g','0',SHELF_R[step])
    if step<0: n.r('A','0',SHELF_R[-step])
    n.op('A','m','o'); return n

def high(f,step):
    n=Net()
    top=['in','t1','t2','t3','t4','M']; bot=['M','b1','b2','b3','b4','o']
    for i,v in enumerate([560,470,360,430,750]): n.r(top[i],top[i+1],v)
    for i,v in enumerate([750,430,360,470,560]): n.r(bot[i],bot[i+1],v)
    w1 = 'in' if step>=0 else top[-step]
    w2 = 'o' if step<=0 else bot[5-step]
    cl=[47e-9,33e-9,23.5e-9][f]; cr=[4.7e-9,3.3e-9,2.35e-9][f]
    n.c('M','0',cl); n.c('o',w2 if w2!='o' else 'o',cr) if w2!='o' else None
    n.op(w1,w2,'o'); return n

def mid(f,q,step):
    n=Net()
    n.c('in','bc',2.2e-6); n.r('bc','0',1e6)
    n.c('vo','cc',2.2e-6); n.r('cc','0',1e6)
    n.c('Q','z',4.7e-6); n.r('z','0',1e6)
    if step==0: n.short('W','z')
    else: n.r('bc' if step>0 else 'cc','W',MID_R[abs(step)])
    n.r('W','0',1e6)
    if QR[q]: n.r('W','0',QR[q])
    n.c('W','P',4.7e-6); n.r('P','Q',4.75e3)
    n.r('V1','m2',3.32e3); n.r('V3','m2',3.32e3); n.op('P','m2','V1')
    rf=1/(1/MIDR[f]+1/1e6)
    n.c('V1','a',1e-6); n.r('a','n6',rf); n.c('n6','Q',10e-9); n.op('0','n6','Q')
    n.c('Q','b',1e-6); n.r('b','n9',rf); n.c('n9','V3',10e-9); n.op('0','n9','V3')
    n.r('Q','base',1.5e3); n.r('base','0',1.82e3); n.r('base','0',13e3)
    n.r('in','e',1e3); n.r('vo','e',1e3); n.op('base','e','vo')
    return n

def resp(net,freqs,out='o',sign=1):
    return np.array([sign*net.solve(2*np.pi*f,'in',out) for f in freqs])
def db(h): return 20*np.log10(np.abs(h))
def low_db(f,s,fr): return db(resp(low(f,s),fr))
def high_db(f,s,fr): return db(resp(high(f,s),fr))
def mid_db(f,q,s,fr): return db(resp(mid(f,q,s),fr,'vo',-1))
