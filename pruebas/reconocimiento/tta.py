exec(open(__file__.replace("tta.py","comun.py"),encoding="utf8").read())
import soxr,pickle
m=carga(); A={}
for n in N:
    x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True); x=x.mean(1); A[n]={}
    for g in (-12,-6,0,6,12,18): A[n]["g%d"%g]=adtof(m,espectro(x*10**(g/20)))
    A[n]["pico"]=20*np.log10(np.abs(x).max())
    for v in (.94,.97,1.03,1.06):  # más lento o más rápido (cambia también la afinación)
        a=adtof(m,espectro(soxr.resample(x,44100,int(44100*v),"HQ"))); T=len(A[n]["g0"]); t=np.arange(T)*v
        i=np.clip(t,0,len(a)-1); k=i.astype(int); k1=np.minimum(k+1,len(a)-1); w=(i-k)[:,None]; A[n]["v%g"%v]=a[k]*(1-w)+a[k1]*w
pickle.dump(A,open(M/"tta.pkl","wb"))
for k in ("g-12","g-6","g0","g6","g12","g18","v0.94","v0.97","v1.03","v1.06"): informe(k,{n:picos(A[n][k]) for n in N})
def med(ks): return {n:np.mean([A[n][k] for k in ks],0) for n in N}
for nom,ks in (("media velocidades",("g0","v0.94","v0.97","v1.03","v1.06")),("media volumen",("g-6","g0","g6","g12")),("media todo",("g0","g6","g12","v0.94","v0.97","v1.03","v1.06"))): informe(nom,{n:picos(v) for n,v in med(ks).items()})
