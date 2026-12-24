"""Bajo: ¿cuánto adelantar? Guarda las notas y prueba desplazamientos; elegido en unas pistas y examinado en otras."""
import sys,pickle; from pathlib import Path; T=Path(__file__).parent
f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); import torch,yaml; torch.cuda.set_per_process_memory_fraction(.2); D=[]
for d in sorted((R/"datos/babyslakh_16k").iterdir()):
    for s,i in yaml.safe_load((d/"metadata.yaml").read_text())["stems"].items():
        if i["inst_class"]=="Bass" and (d/f"MIDI/{s}.mid").exists() and (d/f"stems/{s}.wav").exists():
            ref=[(a-20,b-20,p-12) for a,b,p in de_midi(d/f"MIDI/{s}.mid",50) if a>=20]
            if len(ref)>=10: D.append((d.name,ref,plano(m.alta_resolucion(base.cargar_audio(d/f"stems/{s}.wav")[:,SR*20:SR*50],SR,"bajo")))); break
pickle.dump(D,open(T/"bajo.pkl","wb")); DS=(0,-5,-10,-15,-20)
for tol in(.05,.025): X=np.array([[puntuar(r,[(max(0,a+d/1000),b,p) for a,b,p in e],tol)["F"] for _,r,e in D] for d in DS]); print("tolerancia ±%d ms"%(tol*1000),dict(zip(DS,X.mean(1).round(4))),"mejora con -10 en",int((X[2]>X[0]).sum()),"empeora en",int((X[2]<X[0]).sum()),"de",len(D))
