"""Ajusta la decisión de percusión con las funciones del motor. Elige en una mitad de los loops reservados y examina en la otra."""
exec(open(__file__.replace("perc4.py","comun.py"),encoding="utf8").read()); sys.path.insert(0,str(M)); from red import *
import pickle,itertools; from atm import oido; torch.set_num_threads(4); Z=pickle.load(open(M/"examen.pkl","rb")); BS=pickle.load(open(M/"bs_loops.pkl","rb")); redes=[]
for f in sys.argv[1:]: r=Oido(); r.load_state_dict(torch.load(base.RAIZ/f"datos/oido/red_{f}.pt",map_location="cpu")); redes.append(r.eval())
PS={}; cont={}
for k,z in Z.items():
    with torch.inference_mode(): PS[k]=np.mean([torch.sigmoid(r(torch.from_numpy(z["x"][None].astype("float32")),torch.from_numpy(z["e"][None].astype("float32"))))[0].numpy() for r in redes],0)
    if k.startswith("P|"): _,c,mo,_=k.split("|"); z["i"]=cont.get((c,mo),0); cont[c,mo]=z["i"]+1; z["c"],z["mo"]=c,mo; z["bs"]=BS[f"{c}_{z['i']}_{mo}"]
CS=("cowbell","conga","bongo","shaker","tamb"); L=[k for k in Z if k.startswith("P|") and Z[k]["c"] in CS]; ig={c:{C.index(c)} for c in CS}; ig["cowbell"].add(C.index("agogo")); UE=(.2,.3,.4,.5,.6)
INV={u:sum(len(oido.percusion(PS[n],(u,0,0,4))) for n in N) for u in UE}
def uno(k,cf):
    z=Z[k]; g=oido.percusion(PS[k],cf); a=np.array([t for t,c in g if c in ig[z["c"]]]); r=np.array(sorted(z["r"]))
    return np.array([len(mir_eval.util.match_events(r,a,.05)) if len(a) and len(r) else 0,len(r),len(g)])
CF=[(u,m_,a,4) for u in UE for m_ in(0,1,2) for a in(0,.3,.6)]; TB={cf:{k:uno(k,cf) for k in L} for cf in CF}
def val(cf,ks,det=False):
    o={(c,mo):sum((TB[cf][k] for k in ks if Z[k]["c"]==c and Z[k]["mo"]==mo),np.zeros(3,int)) for c in CS for mo in("solo","mezcla")}; f={k:2*v[0]/max(1,v[1]+v[2]) for k,v in o.items()}
    return f if det else np.mean(list(f.values()))-INV[cf[0]]/20000
mit=[[k for k in L if Z[k]["i"]%2==q] for q in(0,1)]; tot={}
for q in(0,1):
    b=max(CF,key=lambda cf:val(cf,mit[q])); print("elige con mitad",q,b,round(val(b,mit[q]),3),"-> examen en la otra",round(val(b,mit[1-q]),3)); 
    for k in mit[1-q]: tot[k]=TB[b][k]
for mo in("solo","mezcla"):
    print(mo," ".join(f"{c}: F {2*v[0]/max(1,v[1]+v[2]):.2f} (R {v[0]/v[1]:.2f} P {v[0]/max(1,v[2]):.2f})" for c in CS for v in [sum(tot[k] for k in L if Z[k]["c"]==c and Z[k]["mo"]==mo)]))
b=max(CF,key=lambda cf:val(cf,L)); print("con todo:",b,round(val(b,L),3),"| mejor F por umbral",{u:round(float(max(val(c,L)+INV[u]/20000 for c in CF if c[0]==u)),3) for u in UE}); print("inventadas en 60 baterías por umbral",INV,"de",sum(len(REF[n]) for n in N))
print("dónde se inventan:",{n[:24]:x for n in N if (x:=len(oido.percusion(PS[n],(b[0],0,0,4))))>12})
