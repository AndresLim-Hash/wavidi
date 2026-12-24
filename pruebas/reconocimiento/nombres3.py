"""Ajuste de nombres con batería tocada y programada a la vez. Se examina dejando fuera cada pieza."""
import pickle,sys; from pathlib import Path; T=Path(__file__).parent; sys.stdout.reconfigure(encoding="utf8"); import numpy as np
O=[o for f in sorted(T.glob("rn_?.pkl")) for o in pickle.load(open(f,"rb"))]; lo=lambda p:np.log(np.clip(p,1e-4,1-1e-4)/(1-np.clip(p,1e-4,1-1e-4))); print(len(O),"piezas")
def junta(tono,a,b,c,d,si,no):
    X=[]
    for gi,(g,_,ref,q) in enumerate(O):
        if not q: continue
        for t,p in q["n"]:
            if p!=tono: continue
            r=[k for s,k in ref if abs(s-t)<.05]; y=1 if any(k==si for k in r) and not any(k==no for k in r) else 0 if any(k==no for k in r) and not any(k==si for k in r) else 2 if any(k==si for k in r) else -1
            if y<0: continue
            i=int(round(t*100)); w=q["red"][max(0,i-3):i+4].max(0).astype(float); k=int(np.abs(q["ts"]-t).argmin()); X.append((lo(w[a])-lo(w[b]),np.log(q["bs"][k,c]+1e-4)-np.log(q["bs"][k,d]+1e-4),max(-60,q["co"][k]),lo(w[a]),lo(w[b]),y,gi,g=="MDB"))
    return np.array(X,float)
def aj(X,y,p,it=1500):
    mu,sd=X.mean(0),X.std(0)+1e-9; Q=np.c_[(X-mu)/sd,np.ones(len(X))]; w=np.zeros(Q.shape[1])
    for _ in range(it): z=1/(1+np.exp(-Q@w)); w-=.4*(Q.T@((z-y)*p)/p.sum()+2e-3*np.r_[w[:-1],0])
    return w[:-1]/sd,w[-1]-(w[:-1]*mu/sd).sum()
f1=lambda P,Y:2*np.sum(P&(Y==1))/max(1,P.sum()+(Y==1).sum())
ACT={42:((.791,.664,.104),2.668),49:((.898,.085,.019),1.584),38:((.969,.871,-.079),-.833)}
for nom,tono,ab in (("charles abierto",42,(6,5,6,5,6,5)),("crash",49,(8,7,8,7,8,7)),("aro",38,(2,1,3,1,2,1)),("palmas",38,(3,1,2,1,3,1))):
    A=junta(tono,*ab); A=A[A[:,5]<2]; Y=A[:,5]; G=A[:,6]; md=A[:,7]==1; pe=np.where(md,1/max(1,md.sum()),1/max(1,(~md).sum())); pe=pe/pe.mean()
    inf=lambda P:"  ".join(f"{q}: F1 {f1(P[s],Y[s]):.3f} ({int((P[s]&(Y[s]==1)).sum())}/{int((Y[s]==1).sum())}, falsos {int((P[s]&(Y[s]==0)).sum())})" for q,s in (("tocada",md),("programada",~md)))
    print(nom)
    if nom!="palmas": w,c=ACT[tono]; print("   puesto ahora ",inf(A[:,:3]@np.array(w)>c))
    print("   red sola >0  ",inf(A[:,0]>0))
    for t,cs in (("red",[0]),("red+BS",[0,1]),("red+cola",[0,2]),("las tres",[0,1,2])):
        P=np.zeros(len(Y),bool)
        def corte(tr):
            w,b=aj(A[tr][:,cs],Y[tr],pe[tr]); s=A[:,cs]@w+b; us=np.arange(-3,3,.2); v=[f1(s[tr&md]>u,Y[tr&md])*(Y[md]==1).any()+f1(s[tr&~md]>u,Y[tr&~md]) for u in us]; v=np.convolve(v,[.25,.5,.25],"same"); return w,b,us[int(np.argmax(v[1:-1]))+1],s
        gs=np.unique(G)%8
        for q in np.unique(G%8): tr=G%8!=q; w,b,u,s=corte(tr); P[~tr]=s[~tr]>u
        w,b,u,s=corte(np.ones(len(Y),bool)); print("  ",t.ljust(12),inf(P),"| pesos",w.round(3).tolist(),"corte",round(float(u-b),3))
