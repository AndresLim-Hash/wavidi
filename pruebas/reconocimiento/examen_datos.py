exec(open(__file__.replace("examen_datos.py","comun.py"),encoding="utf8").read()); sys.path.insert(0,str(M)); from red import *
import pickle; from collections import defaultdict
CL={"cowbell":"cowbell","conga":"conga","bongo":"bongo","shaker":"shaker","tamb":"tamb","guiro":"guiro","triangle":"triangle","timbale":"timbale","agogo":"agogo"}
m=carga(); Z={}
def mete(k,x,**d): S=nivel(espectro(x)); Z[k]=dict(x=S.astype("float16"),e=interno(m,[S])[0],a0=adtof(m,espectro(x*10**(-4/20)/(np.abs(x).max()+1e-9))).astype("float16"),**d)
for n in N: x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True); mete(n,x.mean(1))
def inicios(x):
    s=np.abs(torch.stft(torch.from_numpy(x),1024,441,window=torch.hann_window(1024),return_complex=True).numpy()); s=np.log1p(100*s/s.max()); f=np.maximum(0,s[:,2:]-s[:,:-2]).mean(0); u=.25*np.percentile(f,99)
    return [(i+1)/100 for i in range(3,len(f)-3) if f[i]>u and f[i]==f[i-3:i+4].max()]
from loops import reparto; fs=reparto()[1]; print({c:len(v) for c,v in fs.items()})
(M/'loops').mkdir(exist_ok=True); json_={}
bat=[]
for n in GR["MDB"]:
    if re.search("Rock_|Britpop|Hendrix|Rockabilly|Grunge|Zeppelin|SpeedMetal",n): x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True); bat.append((n,x.mean(1)[:44100*10].astype("float32")))
for c,ps in fs.items():
    for i,p in enumerate(ps[::max(1,len(ps)//30)][:30]):
        x=base.cargar_audio(p).mean(0)[:44100*10]; r=inicios(x); sf.write(M/"loops"/f"{c}_{i}_solo.wav",x,44100); json_[f"{c}_{i}_solo"]=dict(r=r); mete(f"P|{c}|solo|{p.stem}",x,r=r)
        n,b=bat[i%len(bat)]; l=min(len(b),len(x)); y=b[:l]/np.sqrt((b[:l]**2).mean())+.6*x[:l]/np.sqrt((x[:l]**2).mean()+1e-9); r2=[t for t in r if t<l/44100-.05]; b2=[(t,q) for t,q in crudo(n) if t<l/44100]; sf.write(M/"loops"/f"{c}_{i}_mezcla.wav",(y*.8/np.abs(y).max()).astype("float32"),44100); json_[f"{c}_{i}_mezcla"]=dict(r=r2,b=b2); mete(f"P|{c}|mezcla|{p.stem}",(y*.8/np.abs(y).max()).astype("float32"),r=[t for t in r if t<l/44100-.05],b=[(t,q) for t,q in crudo(n) if t<l/44100])
json.dump(json_,open(M/"loops/ref.json","w")); pickle.dump(Z,open(M/"examen.pkl","wb")); print({c:len(v) for c,v in fs.items()},len(Z))
