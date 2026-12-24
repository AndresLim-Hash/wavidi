import sys; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor"); sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\pruebas")
sys.argv=["medir.py","nada","0"]
import torch; torch.cuda.set_per_process_memory_fraction(.38)
import numpy as np; from atm import base, modelos as m, midi
from pathlib import Path
fs=sorted(Path(r"H:\Proyectos de IA\VocalChief").rglob("vocadito/Audio/*.wav")) if not (base.RAIZ/"datos/vocadito").exists() else sorted((base.RAIZ/"datos/vocadito/Audio").glob("*.wav"))
print(len(fs))
for ruta in fs[::max(1,len(fs)//8)][:8]:
    x=base.cargar_audio(ruta)[:,:44100*60]; p=m.voz(x,44100)
    d=np.array([v for n in p.notas for _,v in n.curva or ()]); mx=[max((abs(v) for _,v in n.curva or ()),default=0) for n in p.notas]
    print(str(ruta)[-30:],"notas",len(mx),"con >2 st",sum(v>2.05 for v in mx),"tiempo >2 st %.2f%%"%(100*np.mean(np.abs(d)>2.05)),"max %.1f"%max(mx),"rango",midi.rango_necesario(p),flush=True)
