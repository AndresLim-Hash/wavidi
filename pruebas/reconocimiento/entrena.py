import sys,time; exec(open(__file__.replace("entrena.py","comun.py"),encoding="utf8").read()); sys.path.insert(0,str(M)); from red import *
import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)
torch.set_num_threads(10); torch.manual_seed(int(sys.argv[2])); rng=np.random.default_rng(int(sys.argv[2])); EP=int(sys.argv[3]); D=base.RAIZ/"datos/oido"
def junta(q):
    X=[];E=[];Y=[]
    for f in sorted(D.glob(f"{q}_*.npy")):
        if f.stem=="val_0": continue
        x=np.load(f,mmap_mode="r"); fe=D/f"adtof_{f.stem}.npz"
        if not fe.exists():
            global mod; mod=globals().get("mod") or carga(); z=np.stack([nivel(np.asarray(v,"float32")) for v in x]); np.savez(fe,x=z.astype("float16"),e=interno(mod,z))
        z=np.load(fe); X.append(z["x"]); E.append(z["e"])
        for l in json.load(open(f.with_suffix(".json"))):
            y=np.zeros((1600,len(C)),"float32")
            for t,c in l:
                k=int(round(t*100))
                for j,v in((k-1,.4),(k+1,.4),(k,1.)):
                    if 0<=j<1600: y[j,c]=max(y[j,c],v)
            Y.append(y)
    return np.concatenate(X),np.concatenate(E),np.stack(Y)
Xv,Ev,Yv=junta("val"); X,E,Y=junta("train"); print(X.shape,Xv.shape,flush=True)
red=Oido(); op=torch.optim.AdamW(red.parameters(),2e-3,weight_decay=1e-2); lote=12; W=800; pasos=EP*len(X)//lote; sch=torch.optim.lr_scheduler.OneCycleLR(op,3e-3,total_steps=pasos,pct_start=.15); media=None; t0=time.time(); ac=0
freq=(Y==1).mean((0,1)); pw=torch.tensor(np.clip((.004/np.maximum(freq,1e-5))**.5*2,1.5,8),dtype=torch.float32)
def evalua(r):
    r.eval(); P=[]
    with torch.inference_mode():
        for i in range(0,len(Xv),10): P.append(torch.sigmoid(r(torch.from_numpy(Xv[i:i+10].astype("float32")),torch.from_numpy(Ev[i:i+10].astype("float32")))).numpy())
    r.train(); P=np.concatenate(P); o={}
    for c in range(len(C)):
        b=0
        for u in(.2,.3,.4,.5,.6):
            k=np.zeros((1,3),int)
            for p,y in zip(P[:150],Yv): k+=cuenta([(t/100,0) for t in np.flatnonzero(y[:,c]==1)],[(t,0) for t,_ in picos(p[:,[c]],[u],1)],1)
            b=max(b,F(k[0]))
        o[C[c]]=round(float(b),2)
    return o
for p in range(pasos):
    i=rng.integers(0,len(X),lote); a=int(rng.integers(0,1600-W)); x=X[i,a:a+W].astype("float32"); e=E[i,a:a+W].astype("float32"); x=np.maximum(0,x+rng.uniform(-.25,.2,(lote,1,1)).astype("float32")*(x>0))
    if rng.random()<.5: f=int(rng.integers(0,76)); x[:,:,f:f+int(rng.integers(2,10))]=0
    z=red(torch.from_numpy(x),torch.from_numpy(e),torch.from_numpy((rng.random(lote)>.15).astype("float32"))); y=torch.from_numpy(Y[i,a:a+W])
    L=Fn.binary_cross_entropy_with_logits(z,y,pos_weight=pw); op.zero_grad(); L.backward(); nn.utils.clip_grad_norm_(red.parameters(),1.); op.step(); sch.step(); ac+=L.item()
    if p%200==199: print(p+1,"/",pasos,"perdida %.4f"%(ac/200),"min %.1f"%((time.time()-t0)/60),flush=True); ac=0
    if p%1200==1199 or p==pasos-1: torch.save(red.state_dict(),D/f"red_{sys.argv[1]}.pt"); print(evalua(red),flush=True)
