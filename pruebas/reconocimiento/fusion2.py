"""Detección: ADTOF + red nueva. Pesos y umbrales por familia elegidos en media colección y examinados en la otra media."""
exec(open(__file__.replace("fusion2.py","comun.py"),encoding="utf8").read()); sys.path.insert(0,str(M)); from red import *
import pickle; torch.set_num_threads(4); Z=pickle.load(open(M/"examen.pkl","rb")); A=pickle.load(open(M/"tta.pkl","rb")); redes=[]
for f in sys.argv[1:]: r=Oido(); r.load_state_dict(torch.load(base.RAIZ/f"datos/oido/red_{f}.pt",map_location="cpu")); redes.append(r.eval())
def en(n,g):
    g=float(np.clip(g,-12,18)); a=int(min(12,np.floor(g/6)*6)); w=(g-a)/6; return (1-w)*A[n]["g%d"%a]+w*A[n]["g%d"%(a+6)]
FD=np.array([0,1,1,1,3,2,2,4,4]); lg=lambda p:np.log(np.clip(p.astype(float),1e-4,1-1e-4)/(1-np.clip(p.astype(float),1e-4,1-1e-4))); sg=lambda x:1/(1+np.exp(-x)); P={}
for n in N:
    z=Z[n]
    with torch.inference_mode(): p=np.mean([torch.sigmoid(r(torch.from_numpy(z["x"][None].astype("float32")),torch.from_numpy(z["e"][None].astype("float32"))))[0].numpy() for r in redes],0)
    P[n]=np.stack([p[:,np.flatnonzero(FD==f)].max(1) for f in range(5)],1)
mit=[[n for g in GR.values() for i,n in enumerate(g) if i%2==k] for k in(0,1)]; US=np.round(np.arange(.1,.6,.04),2); WS=(0,.15,.3,.45,.6,.75,.9,1)
act={n:en(n,float(np.clip(-6-A[n]["pico"],0,12))) for n in N}; TB={}
for n in N:
    a=lg(act[n]); b=lg(P[n]); L=min(len(a),len(b))
    for w in WS:
        m_=sg(w*a[:L]+(1-w)*b[:L])
        for u in US: TB[w,u,n]=cuenta(REF[n],picos(m_,[u]*5))
HOY={n:cuenta(REF[n],picos(A[n]["g0"])) for n in N}
def elige(ns,tope):
    """Mejor media de grupos; por familia, ningún grupo puede quedar más de `tope` por debajo de hoy."""
    el=[]
    for f in range(5):
        gs=[g for g,q in GR.items() if sum(REF_N[n][f] for n in q if n in ns)>5]
        if not gs: el.append((.15,.26)); continue
        hoy=np.array([F(sum(HOY[n][f] for n in GR[g] if n in ns)) for g in gs]); tab={}
        for w in WS:
            v=np.array([[F(sum(TB[w,u,n][f] for n in GR[g] if n in ns)) for g in gs] for u in US]); v=np.stack([np.convolve(np.pad(c,1,mode="edge"),[.25,.5,.25],"valid") for c in v.T],1)
            for u,c in zip(US,v): tab[w,float(u)]=c
        ok={k:c.mean() for k,c in tab.items() if (c>=hoy-tope).all()} or {k:(c-hoy).min() for k,c in tab.items()}; el.append(max(ok,key=ok.get))
    return el
REF_N={n:[sum(1 for _,k in REF[n] if k==f) for f in range(5)] for n in N}; S=[set(q) for q in mit]
def suma(tot): return " | ".join(f"{g} {F(sum(tot[n] for n in ns).sum(0)):.3f} ("+" ".join(f"{F(sum(tot[n][i] for n in ns)):.2f}" for i in range(5) if sum(REF_N[n][i] for n in ns))+")" for g,ns in GR.items())
print("hoy".ljust(26),suma(HOY))
for tope in(1,.02,.01,.0):
    tot={}
    for k in(0,1):
        el=elige(S[k],tope)
        for n in S[1-k]: tot[n]=np.stack([TB[(*el[f],n)][f] for f in range(5)])
    fin=elige(set(N),tope); t2={n:np.stack([TB[(*fin[f],n)][f] for f in range(5)]) for n in N}; print(f"tope {tope}".ljust(26),suma(tot)); print("   con todo".ljust(26),suma(t2),fin)
