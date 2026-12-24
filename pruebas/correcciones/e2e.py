import sys; sys.path[:0]=[r"H:\Proyectos de IA\AudioToMidi\motor"]
import torch; torch.cuda.set_per_process_memory_fraction(.15)
import numpy as np, mido, pretty_midi, tempfile, csv, json; from pathlib import Path; from collections import Counter
from atm import base, modelos as m, midi
from atm.base import Nota, Pista
from atm.afinacion import poner_curvas
# 1. nombres de bateria con la funcion real del motor, contra las anotaciones
R=base.RAIZ/"vendor/MDBDrumsPlusPlus"; G={37:"aro",38:"caja",40:"caja",39:"palmas",42:"cerrado",44:"cerrado",46:"abierto",51:"ride",53:"ride",59:"ride",49:"crash",52:"crash",55:"crash",57:"crash"}
C=Counter(); perc=0; tot=0; seg=0
import time
for f in csv.DictReader(open(R/"metadata.csv",encoding="utf8")):
    x=base.cargar_audio(R/f["audio_path"]); p=m.bateria(x,44100); tot+=len(p.notas); perc+=sum(n.tono not in(36,47) and n.tono not in G for n in p.notas)
    for i in pretty_midi.PrettyMIDI(str(R/f["midi_path"])).instruments:
        for r in i.notes:
            if r.pitch not in G: continue
            fam={"aro":1,"caja":1,"palmas":1,"cerrado":2,"abierto":2,"ride":3,"crash":3}
            c=[(abs(n.inicio-r.start),n.tono) for n in p.notas if n.tono in G and fam[G[n.tono]]==fam[G[r.pitch]] and abs(n.inicio-r.start)<.05]
            if c: C[G[r.pitch],G[min(c)[1]]]+=1
print("nombres",{a:f"{C[a,a]} de {sum(v for (x,_),v in C.items() if x==a)}" for a in ("caja","aro","cerrado","abierto","ride","crash")},"| percusion inventada",perc,"de",tot)
# 2. glide de 5 st con cada rango: lo que llega al archivo MIDI
t=np.arange(int(16000*1.4))/16000; st=np.interp(t,[.2,1.2],[0,5]); ph=2*np.pi*np.cumsum(440*2**((60+st-69)/12))/16000
x=sum(np.sin(k*ph)/k for k in range(1,8)).astype("float32")*.2
n=Nota(0,1.4,60); poner_curvas([n],x,16000,"cpu"); d=Path(tempfile.mkdtemp())
for rb in (2,12,24,48,None):
    midi.escribir([Pista("Voz",52,notas=[n])],d/"g.mid",120,4,False,rango=rb); mf=mido.MidiFile(d/"g.mid"); r=None; s=0; ev=[]
    for e in mf.tracks[1]:
        s+=e.time/960*.5
        if e.type=="control_change" and e.control==6: r=e.value
        if e.type=="pitchwheel": ev.append((s,e.pitch*r/8192))
    y=np.interp(np.linspace(.05,1.35,200),*zip(*ev)); print("bend",rb,"-> RPN",r,"final %.2f"%ev[-1][1],"error medio %.3f"%np.abs(y-np.interp(np.linspace(.05,1.35,200),[.2,1.2],[0,5])).mean())
