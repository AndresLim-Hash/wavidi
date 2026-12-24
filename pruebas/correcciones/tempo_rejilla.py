import sys,json; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor")
import numpy as np; from pathlib import Path; from atm import midi
for x in json.load(open(sys.argv[1])):
    f=Path(x["f"]); out=[]
    for proy in (None,100.0):
        r=midi.Rejilla(np.array(x["p"]),np.array(x["q"]),proy,nombre=f.stem,duracion=x["d"]); out.append(f"{r.bpm:6.1f} {r.origen[:9]:9} desf {r.desfase} c{r.compas}")
    print(x["g"][:3],f.stem[-34:].ljust(34),"|"," | con 100: ".join(out))
