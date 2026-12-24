"""Consenso contra lectura única en piezas que no se usaron para elegir la regla. uso: consenso.py guitarra|bajo parte de"""
import sys,re; from pathlib import Path
que,parte,de=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec"))
import torch; torch.cuda.set_per_process_memory_fraction(.2)
K=("F","Fc","P","R","sesgo")
def casos():
    if que=="guitarra":
        for j in sorted((VC/"guitarset/raw_ann").glob("*.jams"))[222::7][parte::de]:
            ref=[(o["time"],o["time"]+o["duration"],round(o["value"])) for a in json.loads(j.read_text())["annotations"] if a["namespace"]=="note_midi" for o in a["data"]]
            yield j.stem,base.cargar_audio(VC/"guitarset/audio_mono-mic"/(j.stem+"_mic.wav"))[:,:SR*30],[r for r in ref if r[0]<29.95]
    else:
        import yaml
        for d in sorted((R/"datos/babyslakh_16k").iterdir())[parte::de]:
            for s,i in yaml.safe_load((d/"metadata.yaml").read_text())["stems"].items():
                if i["inst_class"]=="Bass" and (d/f"MIDI/{s}.mid").exists() and (d/f"stems/{s}.wav").exists():
                    ref=[(a-20,b-20,p-12) for a,b,p in de_midi(d/f"MIDI/{s}.mid",50) if a>=20]
                    if len(ref)>=10: yield d.name,base.cargar_audio(d/f"stems/{s}.wav")[:,SR*20:SR*50],ref; break
for n,x,ref in casos():
    a,b=(puntuar(ref,plano(m.alta_resolucion(x,SR,que,consenso=c))) for c in(False,True)); print("R",n,*(f"{a[k]:.4f} {b[k]:.4f}" for k in K),flush=True)
