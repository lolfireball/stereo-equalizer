# Compares the built library with the circuit solved directly, at every position of every switch.
import subprocess, sys, numpy as np
from circuit import *
FLAT=[1,5,5,5,1,1,5,1,1]
jobs=[]
for f in range(3):
    for g in range(11): jobs.append(('low',f,g))
for f in range(3):
    for g in range(11): jobs.append(('high',f,g))
for f in range(11):
    for q in range(3):
        for g in range(11): jobs.append(('mid',f,q,g))
def params(j):
    v=list(FLAT)
    if j[0]=='low': v[0],v[1]=j[1],j[2]
    elif j[0]=='high': v[5],v[6]=j[1],j[2]
    else: v[2],v[4],v[3]=j[1],j[2],j[3]
    return ' '.join(map(str,v))
out=subprocess.run(['./harness',sys.argv[1],'response'],input='\n'.join(map(params,jobs)).encode(),capture_output=True,check=True).stdout
N=1<<16; ir=np.frombuffer(out,np.float32).reshape(len(jobs),N)
fr=np.fft.rfftfreq(N,1/44100)
idx=np.unique([np.argmin(abs(fr-f)) for f in np.geomspace(20,20000,60)]); f=fr[idx]
fw=88200/np.pi*np.tan(np.pi*f/88200)   # where the trapezoidal rule puts each frequency
def scaled(net, k, only=None):
    net.C=[(a,b,v*k if only is None or v==only else v) for a,b,v in net.C]; return net
def wf(f0): x=np.pi*f0/88200; return x/np.tan(x)
def built(j,x):
    if j[0]=='low': return low_db(j[1],j[2]-5,x)
    if j[0]=='high': return db(resp(scaled(high(j[1],j[2]-5),wf(13800)),x))
    rf=1/(1/MIDR[j[1]]+1e-6)
    return db(resp(scaled(mid(j[1],j[2],j[3]-5),wf(1/(2*np.pi*rf*10e-9)),10e-9),x,'vo',-1))
err=0; warp={}
for j,h in zip(jobs,ir):
    got=20*np.log10(abs(np.fft.rfft(h)[idx]))
    model=(lambda x: low_db(j[1],j[2]-5,x)) if j[0]=='low' else (lambda x: high_db(j[1],j[2]-5,x)) if j[0]=='high' else (lambda x: mid_db(j[1],j[2],j[3]-5,x))
    err=max(err,np.max(abs(got-built(j,fw))))
    d=abs(got-model(f))
    for lim in (10000,16000,20000):
        k=(j[0],lim); warp[k]=max(warp.get(k,0),d[f<=lim*1.001].max())
print(len(jobs),'positions, largest difference from the circuit: %.4f dB'%err)
for k,v in warp.items(): print('  against the analog curve, %-4s up to %5d Hz: %.2f dB'%(k[0],k[1],v))
