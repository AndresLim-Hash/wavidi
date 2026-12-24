import sys,re; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor")
import numpy as np, glob, json
from pathlib import Path
from atm import base, midi
import torch; torch.cuda.set_per_process_memory_fraction(.2)
from beat_this.inference import Audio2Beats
m=Audio2Beats(checkpoint_path=str(base.MODELOS/"beat_this-final0.ckpt"),device="cuda",dbn=False)
R=base.RAIZ; H=Path.home()
c=[Path(json.load(open(H/"Documents/AudioToMidi/sesiones/35960d8a047a4ee59119c3a0c925ae29.json",encoding="utf8"))["fiel"])]
voz=[p for p in c[0].parents[1].glob("*.wav")][:6]
esp=[p for p in (H/"Documents/Splice/Samples/packs").rglob("*.wav")]; rng=np.random.default_rng(3); rng.shuffle(esp)
def tam(p):
    try: return p.stat().st_size
    except OSError: return 0
esp=[p for p in esp if re.search(r"(?<!\d)(\d{2,3})(?!\d)",p.stem) and 3e5<tam(p)<1.5e7][:75]
G={"voz":voz,"splice":esp,"mdb":sorted((R/"vendor/MDBDrumsPlusPlus/audio").glob("*.wav"))[:6],"maestro":sorted((R/"datos/maestro").glob("*.wav"))[:4],"slakh":[d/"mix.wav" for d in sorted((R/"datos/babyslakh_16k").iterdir())[:6]]}
L=[]
for g,fs in G.items():
    for f in fs:
        x=base.cargar_audio(f)[:,:44100*45]; d=x.shape[1]/44100; p,q=map(np.asarray,m(x.T,44100)); r=midi.Rejilla(p,q)
        dd=np.diff(p); rg=float(np.mean(np.abs(dd[1:]/dd[:-1]-1)<.25)) if len(p)>3 else 0
        cv=float(np.std(dd)/np.mean(dd)) if len(p)>3 else 9
        L.append(dict(g=g,f=str(f),d=d,p=p.tolist(),q=q.tolist())); print(g,f.stem[-34:],f"d {d:.2f} n {len(p)} bpm {r.bpm:.1f} est {int(r.estable)} reg {rg:.2f} cv {cv:.2f}",flush=True)
json.dump(L,open(sys.argv[1],"w"))
