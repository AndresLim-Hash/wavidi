"""Voz: motor de antes contra motor nuevo, en las 20 canciones que no se usaron. También con el tono redondeado, como sale en el MIDI."""
import sys,importlib.util; from pathlib import Path; parte,de=int(sys.argv[1]),int(sys.argv[2]); T=Path(__file__).parent
f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); import torch; torch.cuda.set_per_process_memory_fraction(.25)
q=Path(r"H:\Proyectos de IA\AudioToMidi\motor\atm\modelos.py"); sp=importlib.util.spec_from_file_location("atm.modelos_antes",T/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v)
fs=sorted((VC/"vocadito/Audio").glob("*.wav")); us={f for f in fs[::2]}; ot=[f for f in fs if f not in us][parte::de]
for w in ot:
    refs=[[(a,a+d,69+12*np.log2(h/440)) for a,h,d in np.loadtxt(VC/f"vocadito/Annotations/Notes/{w.stem}_notes{an}.csv",delimiter=",",ndmin=2)] for an in("A1","A2")]
    x=base.cargar_audio(w)[:,:SR*30]; refs=[[r for r in q if r[0]<29.95] for q in refs]; o=[]
    for mod in(v,m):
        n=mod.voz(x,SR,curva=False).notas; o+=[np.mean([puntuar(r,[(z.inicio,z.fin,z.exacto) for z in n])[k] for r in refs]) for k in("F","Fc")]
    print("R",w.stem,*(f"{z:.4f}" for z in o),f"{puntuar(*refs)['F']:.4f}",flush=True)
