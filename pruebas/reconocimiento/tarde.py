"""¿Dónde empieza de verdad la nota en el audio, respecto a la anotación? Bajos sueltos de BabySlakh."""
import sys; from pathlib import Path
f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); import yaml,soundfile as sf
for d in sorted((R/"datos/babyslakh_16k").iterdir()):
    for s,i in yaml.safe_load((d/"metadata.yaml").read_text())["stems"].items():
        if i["inst_class"]!="Bass" or not (d/f"MIDI/{s}.mid").exists() or not (d/f"stems/{s}.wav").exists(): continue
        x,fs=sf.read(d/f"stems/{s}.wav",frames=16000*60,dtype="float32"); x=x if x.ndim==1 else x.mean(1); ref=sorted(de_midi(d/f"MIDI/{s}.mid",59)); q=[]; fin=-1
        for a,b,p in ref:
            if a-fin>.08 and a>.2 and b-a>.08:   # solo tras un silencio: el principio se ve sin duda
                k=int(a*fs); w=np.abs(x[k-int(.06*fs):k+int(.14*fs)]); e=np.convolve(w,np.ones(48)/48,"same"); pico=e.max(); base_=e[:int(.03*fs)].max()
                if pico>8*base_+1e-4: q.append([(np.argmax(e>pico*u)/fs-.06)*1000 for u in(.1,.5)])
            fin=max(fin,b)
        if len(q)>5: q=np.array(q); print(d.name,i["program_num"] if "program_num" in i else "",len(q),"empieza a sonar (10 %%) %+.0f ms, a media altura %+.0f ms"%tuple(np.median(q,0)))
        break
