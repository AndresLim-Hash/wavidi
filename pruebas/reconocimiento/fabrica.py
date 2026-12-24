"""Fabrica ritmos etiquetados: interpretaciones de GMD (MIDI humano) con sonidos reales y percusión añadida.
uso: fabrica.py train|val n semilla trabajador"""
import sys,csv,json,os,random; sys.path[:0]=[r"H:\Proyectos de IA\AudioToMidi\motor"]
import numpy as np,soundfile as sf,soxr,pretty_midi; from pathlib import Path; from collections import defaultdict
from scipy.signal import fftconvolve,butter,sosfilt
from atm import base
from adtof_pytorch.audio import create_adtof_processor
import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1),0x4000)  # prioridad baja
que,n,sem=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); rng=np.random.default_rng(1000*sem+(que=="val")); SR=44100; L=16
C=["kick","snare","rim","clap","tom","chh","ohh","ride","crash","cowbell","conga","bongo","shaker","tamb","wood","triangle","guiro","timbale","agogo"]; I={c:i for i,c in enumerate(C)}
D=Path(r"H:\Proyectos de IA\_datos\BeatShuffler"); COL=Path.home()/"Downloads/drum-machines-collection"; G=D/"BeatShufflerTraining/gmd/groove"
cj="entrenamiento" if que=="train" else "validacion"
# sonidos sueltos del catálogo (los de prueba de BeatShuffler no se tocan)
NOM={"Rimshot":"rim","Clap":"clap","Open Hat":"ohh","Closed Hat":"chh","Ride":"ride","Crash":"crash","Cowbell":"cowbell","Conga":"conga","Bongo":"bongo","Shaker":"shaker","Tambourine":"tamb","Wood Block":"wood","Triangle":"triangle","Guiro":"guiro","Timbale":"timbale","Agogo":"agogo"}
SUE=defaultdict(lambda:defaultdict(list))
for r in csv.DictReader(open(r"H:\Proyectos de IA\BeatShuffler\docs\catalogo.csv",encoding="utf8"),delimiter=";"):
    if r["conjunto"]==cj and r["familia"] in NOM and "loop" not in r["ruta"].lower(): SUE[NOM[r["familia"]]][r["maquina"]].append(COL/r["ruta"].replace("\\","/"))
KITS=sorted((D/"BeatShufflerData_D/StemGMD/single_hits/StemGMD_single_hits").iterdir()); KITS=[k for k in KITS if (k.name in("portland","socal"))==(que=="val")]
MQ=defaultdict(lambda:defaultdict(list)); NPY=np.load(D/"BeatShufflerData_F/maquinas/maquinas.npy",mmap_mode="r")
def nombre(x):
    s=x["nombre"].lower()
    if x["pieza"]=="snare": return "clap" if "cla" in s or "clp" in s else "rim" if any(k in s for k in("rim","side","stick","xst")) or s[:2]=="rs" else "snare"
    if x["pieza"]=="cymbal": return "ride" if "rid" in s else "crash" if "cra" in s or "chin" in s or "spl" in s else None
    return {"kick":"kick","tom":"tom","hihat_closed":"chh","hihat_open":"ohh"}[x["pieza"]]
import zlib
for x in json.load(open(D/"BeatShufflerData_F/maquinas/maquinas.json",encoding="utf8")):
    k=nombre(x)
    if k and (zlib.crc32(x["maquina"].encode())%10==0)==(que=="val"): MQ[x["maquina"]][k].append((x["pos"],x["n"]))
MQL=[m for m,v in MQ.items() if {"kick","snare","chh"}<=set(v)]
MIDI=[G/r["midi_filename"] for r in csv.DictReader(open(G/"info.csv",encoding="utf8")) if r["split"]==("train" if que=="train" else "validation") and float(r["duration"])>5]
GM={36:"kick",35:"kick",38:"snare",40:"snare",37:"rim",39:"clap",46:"ohh",26:"ohh",42:"chh",22:"chh",44:"chh",49:"crash",55:"crash",57:"crash",52:"crash",51:"ride",59:"ride",53:"ride",**{k:"tom" for k in(41,43,45,47,48,50,58)}}
def elige(l): return l[int(rng.integers(len(l)))]
def lee(f):
    try: x,s=sf.read(f,always_2d=True,frames=int(4*48000))
    except Exception: return None
    x=x.mean(1).astype("float32")
    if len(x)<200: return None
    if s!=SR: x=soxr.resample(x,s,SR,"HQ")
    m=np.abs(x).max()
    if m<1e-3: return None
    x=x/m; i=int(np.argmax(np.abs(x)>.05)); return x[max(0,i-20):]
def suelto(c):
    for _ in range(6):
        m=elige(list(SUE[c])); x=lee(elige(SUE[c][m]))
        if x is not None: return x
def trozo(p): x=np.asarray(NPY[:,p[0]:p[0]+min(p[1],4*SR)],"float32").mean(0); m=np.abs(x).max()+1e-9; x=x/m; i=int(np.argmax(np.abs(x)>.05)); return x[max(0,i-20):]
def instrumento(c,kit,maq):
    """Devuelve f(velocity)->onda. Batería acústica con 10 capas, máquina o sonido suelto."""
    a={"kick":"kick","snare":"snare","chh":"hihat_closed","ohh":"hihat_open","ride":"ride","crash":"crash_left"}.get(c)
    if kit is not None and (a or c=="tom") and rng.random()<.93:
        capas={}
        def f(v,k=0):
            q=a or("hi_tom","mid_tom","low_tom")[k%3]; j=int(np.clip(round(v/127*9+rng.normal(0,.5)),0,9))
            if (q,j) not in capas: x,_=sf.read(kit/f"{q}-{j}.wav",always_2d=True,frames=4*SR); capas[q,j]=x.mean(1).astype("float32")
            return capas[q,j]
        # se iguala el conjunto a un pico conocido, conservando la dinámica entre capas
        r=np.abs(f(127)).max()+1e-9; return lambda v,k=0:f(v,k)/r*(1 if j_ok else 1)
    if maq is not None and c in MQ[maq]: x=[trozo(elige(MQ[maq][c])) for _ in range(3 if c=="tom" else 1)]
    elif c in SUE and SUE[c]: x=[suelto(c)]; x=[z for z in x if z is not None]
    else: x=[trozo(elige(MQ[elige([m for m in MQ if c in MQ[m]])][c]))]
    if not x: return None
    if c in("conga","bongo","timbale","tom","agogo","cowbell","wood") and len(x)==1: x+= [soxr.resample(x[0],SR,int(SR*r),"HQ") for r in(rng.uniform(1.08,1.35),rng.uniform(.75,.93))]
    p=rng.uniform(1,2.2); br=rng.uniform(0,.7); sua={}
    def f(v,k=0):
        z=x[k%len(x)]; q=int(v//26)
        if (k%len(x),q) not in sua:
            y=z
            if q<4 and br>.1 and c not in("kick",): y=(1-br*(1-q/4))*z+br*(1-q/4)*sosfilt(butter(1,3500,fs=SR,output="sos"),z).astype("float32")
            sua[k%len(x),q]=y
        return sua[k%len(x),q]*(v/127)**p
    return f
j_ok=True
MAS=sem>=20  # tanda cargada de percusión y platos
MEZ={"kick":(0,3),"snare":(-1,3),"rim":(-8,4),"clap":(-3,4),"tom":(-3,3),"chh":(-10,5),"ohh":(-9,5),"ride":(-10,4),"crash":(-6,4)}
def notas(f,ini):
    pm=pretty_midi.PrettyMIDI(str(f)); return sorted((x.start-ini,x.pitch,x.velocity) for i in pm.instruments for x in i.notes if ini<=x.start<ini+L-.3)
FON=sorted((base.RAIZ.parent/"VocalChief/data/guitarset/audio_mono-mic").glob("*.wav"))+sorted((base.RAIZ.parent/"VocalChief/data/vocadito/Audio").glob("*.wav"))
def clip():
    f=elige(MIDI); pm=pretty_midi.PrettyMIDI(str(f)); dur=pm.get_end_time(); ini=float(rng.uniform(0,max(0,dur-L))); ns=notas(f,ini)
    kit=elige(KITS) if rng.random()<.4 else None; maq=elige(MQL) if kit is None else None
    y=np.zeros(SR*L+4*SR,"float32"); lab=[]; r=rng.random(); solo_perc=r<(.35 if MAS else .12)
    modo_hat=rng.random(); inst={}; golpes=defaultdict(list)
    alt=("crash" if MAS and rng.random()<.3 else "ride") if rng.random()<.12 else None  # más ride y crash de los que hay en GMD
    for t,p,v in ns:
        c=GM.get(p)
        if c is None: continue
        if alt and c=="chh" and p!=44: c=alt
        if c=="snare" and rng.random()<0: pass
        golpes[c].append((t,v,{48:0,50:0,45:1,47:1,43:2,58:2,41:2}.get(p,0)))
    if rng.random()<.1 and "snare" in golpes: golpes["clap" if rng.random()<.6 else "rim"]=golpes.pop("snare")
    elif rng.random()<.12 and "snare" in golpes: golpes["clap"]=[g for g in golpes["snare"] if g[1]>85]
    if solo_perc: golpes=defaultdict(list)
    np_=int(rng.integers(1,4)) if solo_perc else (int(rng.integers(1,3)) if rng.random()<(.9 if MAS else .45) else 0)
    if np_:
        for c in rng.permutation(C[9:],)[:np_] if rng.random()<.35 else rng.choice(["conga","bongo","shaker","tamb","cowbell"],np_,replace=False,p=[.32,.28,.16,.12,.12] if MAS else None):
            g=[(t,p,v) for t,p,v in notas(elige(MIDI),0)]; w=rng.random()
            if c in("shaker","tamb","guiro","triangle","cowbell") and w<.7:
                per=60/rng.uniform(70,150)/elige([2,4,4,4,3]); s=rng.uniform(0,.18)*per; h=[((i+(i%2)*0)*per+(i%2)*s+rng.normal(0,.006),.45+.55*(i%elige([2,4])==0)) for i in range(int(L/per)-1)]; golpes[c]=[(max(0,t),np.clip(127*a*rng.uniform(.75,1),15,127),0) for t,a in h if rng.random()<.96]
            else: golpes[c]=[(t,v,(p//2)%3) for t,p,v in g if GM.get(p) in elige([("tom","snare","rim"),("kick","tom"),("snare","ohh"),("chh",),("snare","tom","kick")])]
    if kit is None and rng.random()<.15 and "chh" in golpes: golpes["shaker" if rng.random()<.6 else "tamb"]=golpes.pop("chh")
    ch=None
    for c,gs in golpes.items():
        if not gs: continue
        fx=instrumento(c,kit,maq)
        if fx is None: continue
        mu,sd=MEZ.get(c,(-7,5)); gan=10**(rng.normal(mu,sd)/20)
        if solo_perc: gan=10**(rng.normal(-2,3)/20)
        pista=np.zeros_like(y); ult=-1; arr=sorted(gs)
        cierra=sorted(t for t,_,_ in golpes.get("chh",[])) if c=="ohh" else []
        for i,(t,v,k) in enumerate(arr):
            if t-ult<.02: continue
            ult=t; w=fx(v,k); a=int(t*SR); fin=len(w)
            if c in("ohh","chh","snare","rim","clap") and i+1<len(arr): fin=min(fin,int((arr[i+1][0]-t)*SR)+300) if c=="ohh" else fin
            if cierra:
                z=[q for q in cierra if q>t+.02][:1]
                if z: fin=min(fin,int((z[0]-t)*SR)+400)
            w=w[:min(fin,len(pista)-a)].copy()
            if len(w)<50: continue
            q=min(400,len(w)); w[-q:]*=np.linspace(1,0,q); pista[a:a+len(w)]+=w*gan; nivel=float(np.abs(w).max()*gan); lab.append((t,I[c],nivel))
        y+=pista
    y=y[:SR*L]
    if not lab or np.abs(y).max()<1e-4: return None
    pk=np.abs(y).max(); lab=[(t,c) for t,c,z in lab if z>pk*10**(-46/20)]
    if rng.random()<.5: # sala
        rt=rng.uniform(.08,.9); ir=rng.standard_normal(int(rt*SR)).astype("float32")*np.exp(-6.9*np.arange(int(rt*SR))/(rt*SR)); ir=sosfilt(butter(1,rng.uniform(2000,9000),fs=SR,output="sos"),ir); ir/=np.sqrt((ir**2).sum()); w=fftconvolve(y,ir)[:len(y)]; y=y+w*rng.uniform(.03,.35)
    if rng.random()<.6: # ecualización suave
        for lo,hi in((30,150),(150,800),(800,4000),(4000,16000)): y=y+sosfilt(butter(1,(lo,hi),"bandpass",fs=SR,output="sos"),y)*(10**(rng.uniform(-6,6)/20)-1)*.7
    y=y/np.abs(y).max()
    if rng.random()<.5: k=rng.uniform(1,5); y=np.tanh(k*y)/np.tanh(k)
    if rng.random()<.35: # restos de otros instrumentos, como en una batería separada
        z,s=sf.read(elige(FON),always_2d=True); z=z.mean(1); z=soxr.resample(z,s,SR,"HQ") if s!=SR else z; z=np.resize(z,len(y)); y=y+z/(np.abs(z).max()+1e-9)*10**(rng.uniform(-40,-18)/20)
    if rng.random()<.3: y=y+rng.standard_normal(len(y))*10**(rng.uniform(-80,-50)/20)
    y=(y/np.abs(y).max()*10**(rng.uniform(-9,0)/20)).astype("float32"); return y,lab
if __name__=="__main__":
    PR=create_adtof_processor(); X=[];Y=[]; sal=base.RAIZ/"datos/oido"
    while len(X)<n:
        try: r=clip()
        except (RuntimeError,ValueError,OSError) as e: print("salto",e,flush=True); continue
        if r is None: continue
        y,lab=r; X.append(PR.apply_filterbank(PR.compute_stft(y)).T[:L*100].astype("float16")); Y.append(lab)
        if len(X)<=4 and sem==0: sf.write(sal/f"oye_{que}_{len(X)}.wav",y,SR); print(sorted({C[c] for _,c in lab}),len(lab),flush=True)
        if len(X)%50==0: print(len(X),flush=True)
    np.save(sal/f"{que}_{sem}.npy",np.stack(X)); json.dump(Y,open(sal/f"{que}_{sem}.json","w")); print("hecho",len(X))
