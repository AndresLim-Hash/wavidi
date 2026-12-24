"""Canciones completas: motor de antes y nuevo sobre las mismas pistas separadas. uso: mezcla2.py bass|guitar|drums"""
import sys,importlib.util; from pathlib import Path; T=Path(__file__).parent; que=sys.argv[1]; f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); import torch,yaml; torch.cuda.set_per_process_memory_fraction(.15); torch.set_num_threads(2)
sp=importlib.util.spec_from_file_location("atm.modelos_antes",T/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v); v.__file__=m.__file__; fam={"bass":"Bass","guitar":"Guitar","drums":"Drums"}[que]; O=[]
for z in sorted((T/"stems").glob("*.npz")):
    d=R/"datos/babyslakh_16k"/z.stem; x=np.load(z)[que].astype("float32"); meta=yaml.safe_load((d/"metadata.yaml").read_text())["stems"]
    ref=[q for s,i in meta.items() if i["inst_class"]==fam and (d/f"MIDI/{s}.mid").exists() for q in de_midi(d/f"MIDI/{s}.mid",65,que=="drums")]; ref=[(a-20,b-20,CLASE.get(p,0) if que=="drums" else p-12*(que=="bass")) for a,b,p in ref if a>=20]
    if len(ref)<10: continue
    o=[]
    for mod in(v,m):
        n=mod.bateria(x,SR) if que=="drums" else mod.alta_resolucion(x,SR,{"bass":"bajo","guitar":"guitarra"}[que]); e=plano(n); e=[(a,b,CLASE.get(p,0)) for a,b,p in e if p in CLASE] if que=="drums" else e; r=puntuar(ref,e); o+=[r["F"],puntuar(ref,e,.025)["F"]]
    O.append(o); print("R",que,z.stem,*(f"{q:.3f}" for q in o),flush=True)
O=np.array(O).mean(0); print("MEDIA",que,"±50 ms %.4f -> %.4f   ±25 ms %.4f -> %.4f"%(O[0],O[2],O[1],O[3]),flush=True)
