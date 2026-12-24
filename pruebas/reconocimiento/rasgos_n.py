"""Guarda, por golpe localizado, las señales con que se decide el nombre. uso: rasgos_n.py red parte de"""
import sys,json,pickle; red_,parte,de=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); exec(open(__file__.replace("rasgos_n.py","comun.py"),encoding="utf8").read()); torch.set_num_threads(2); from atm import modelos as m,oido
ruta=base.RAIZ/"datos/oido"; torch.save([torch.load(ruta/f"red_{a}.pt") for a in red_.split(",")],M/f"tmp_{parte}.pt")
class Fal:  # apunta la ruta del modelo a la red que se examina, sin tocar la instalada
    def __truediv__(s,o): return M/f"tmp_{parte}.pt"
oido.MODELOS=Fal(); CAP={}; b0=m._bautizar
def espia(notas,red,audio,sr):
    ts=[]
    for n in sorted(notas,key=lambda n:n.inicio):
        if not ts or n.inicio-ts[-1]>=.03: ts.append(n.inicio)
    CAP.update(ts=np.array(ts),bs=m._nombrar(audio,sr,ts),co=m._colas(base.a_mono(audio,sr,sr),sr,ts),red=red.astype("float16"),n=[(n.inicio,n.tono) for n in notas]); return b0(notas,red,audio,sr)
m._bautizar=espia; O=[]
fs=[("MDB",n) for n in GR["MDB"]]+[("sint",f) for f in sorted((M/"sint").glob("*.wav"))]
RN={35:0,36:0,38:1,40:1,37:2,39:3,42:5,44:5,46:6,51:7,53:7,59:7,49:8,52:8,55:8,57:8,41:4,43:4,45:4,47:4,48:4,50:4}
for g,f in fs[parte::de]:
    x,_=sf.read(B/"wav"/f"{f}.wav" if g=="MDB" else f,always_2d=True,dtype="float32"); x=np.repeat(x,2,1).T if x.shape[1]==1 else x.T; CAP.clear(); m.bateria(x,44100)
    ref=[(t,RN[p]) for t,p in crudo(f) if p in RN] if g=="MDB" else [tuple(q) for q in json.load(open(f.with_suffix(".json")))]; O.append((g,str(f),ref,dict(CAP)))
pickle.dump(O,open(M/f"rn_{parte}.pkl","wb")); print("ok",len(O))
