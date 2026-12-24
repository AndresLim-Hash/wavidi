import sys,pickle; from pathlib import Path; T=Path(__file__).parent; A=sys.argv[1:]; f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); fs=sorted((VC/"vocadito/Audio").glob("*.wav"))[1::2]
if A[0]!="res":
    import torch; torch.cuda.set_per_process_memory_fraction(.25); O=[]
    for w in fs[int(A[0])::3]:
        refs=[[(a,a+d,69+12*np.log2(h/440)) for a,h,d in np.loadtxt(VC/f"vocadito/Annotations/Notes/{w.stem}_notes{an}.csv",delimiter=",",ndmin=2) if a<29.95] for an in("A1","A2")]
        O.append((w.stem,refs,[(z.inicio,z.fin,z.exacto) for z in m.voz(base.cargar_audio(w)[:,:SR*30],SR,curva=False).notas])); pickle.dump(O,open(T/f"voz5_{A[0]}.pkl","wb"))
else:
    D=[o for p in range(3) for o in pickle.load(open(T/f"voz5_{p}.pkl","rb"))]; DS=(0,5,10,15); X=np.array([[np.mean([puntuar(r,[(a+d/1000,b,p) for a,b,p in e])["F"] for r in refs]) for _,refs,e in D] for d in DS]); S=[np.median([puntuar(r,e)["sesgo"]+d for _,refs,e in D for r in refs]) for d in DS]
    for d,x,s in zip(DS,X,S): print(f"adelanto {10-d:3} ms: F {x.mean():.4f}  desfase mediano {s:+.0f} ms  mejor que sin adelanto en {int((x>X[2]+1e-9).sum())}, peor en {int((x<X[2]-1e-9).sum())} de {len(D)}")
