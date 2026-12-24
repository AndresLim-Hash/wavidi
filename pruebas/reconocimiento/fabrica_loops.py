"""Igual que fabrica.py, pero la percusión sale de loops reales de los packs de aprendizaje. uso: fabrica_loops.py train n semilla"""
import sys; from pathlib import Path; T=Path(__file__).parent; sys.path.insert(0,str(T))
s=(T/"fabrica.py").read_text(encoding="utf8").split('if __name__')[0]
s=s.replace("np_=int(rng.integers(1,4)) if solo_perc else","np_=0 if True else").replace("solo_perc=r<(.35 if MAS else .12)","solo_perc=False"); assert "np_=0 if True" in s and "solo_perc=False" in s
exec(s); from loops import reparto; import torch; torch.set_num_threads(1); LO,_=reparto(); PESO={"conga":4,"bongo":4,"shaker":2,"tamb":2,"cowbell":2}; CK=[c for c in LO if LO[c]]; PW=np.array([PESO.get(c,1.) for c in CK],float); PW/=PW.sum()
def inicios(x):
    s=np.abs(torch.stft(torch.from_numpy(x),1024,441,window=torch.hann_window(1024),return_complex=True).numpy()); s=np.log1p(100*s/s.max()); f=np.maximum(0,s[:,2:]-s[:,:-2]).mean(0); u=.25*np.percentile(f,99)
    return [(i+1)/100 for i in range(3,len(f)-3) if f[i]>u and f[i]==f[i-3:i+4].max()]
MEM={}
def loop(c):
    p=elige(LO[c])
    if p not in MEM: x=base.cargar_audio(p).mean(0)[:SR*16]; MEM[p]=x/(np.abs(x).max()+1e-9)
    x=MEM[p]; r=rng.uniform(.86,1.17); x=soxr.resample(x,SR,int(SR*r),"HQ").astype("float32"); x=np.roll(x,-int(rng.integers(0,4))*len(x)//4) if rng.random()<.5 else x
    x=np.tile(x,int(np.ceil(SR*L/len(x))))[:SR*L]; return x,[(t,I[c]) for t in inicios(x) if t<L-.3]
def mezcla():
    n=1 if rng.random()<.7 else 2; cs=rng.choice(CK,n,replace=False,p=PW); solo=rng.random()<.35; y=np.zeros(SR*L,"float32"); lab=[]
    if not solo:
        q=clip()
        if q is None: return None
        y,lab=q; lab=list(lab); y=y/np.sqrt((y**2).mean())
    for c in cs:
        x,l=loop(c)
        for lo,hi in((80,500),(500,3000),(3000,15000)): x=x+sosfilt(butter(1,(lo,hi),"bandpass",fs=SR,output="sos"),x).astype("float32")*float(10**(rng.uniform(-5,5)/20)-1)*.6
        y=y+x/np.sqrt((x**2).mean()+1e-9)*10**(rng.uniform(-4,2)/20 if solo else rng.uniform(-13,0)/20); lab+=l
    return (y/np.abs(y).max()*10**(rng.uniform(-9,0)/20)).astype("float32"),lab
PR=create_adtof_processor(); X=[];Y=[]; sal=base.RAIZ/"datos/oido"
while len(X)<n:
    try: r=mezcla()
    except (RuntimeError,ValueError,OSError) as e: print("salto",e,flush=True); continue
    if r is None: continue
    y,lab=r; X.append(PR.apply_filterbank(PR.compute_stft(y)).T[:L*100].astype("float16")); Y.append([(float(t),int(c)) for t,c in lab])
    if len(X)==2 and sem==41: sf.write(sal/"oye_loops.wav",y,SR)
    if len(X)%25==0: print(len(X),flush=True)
np.save(sal/f"{que}_{sem}.npy",np.stack(X)); json.dump(Y,open(sal/f"{que}_{sem}.json","w")); print("hecho",len(X))
