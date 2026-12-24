import sys,pickle; from pathlib import Path; T=Path(__file__).parent; f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); D=pickle.load(open(T/"ver_voz.pkl","rb")); d=[]
for _,refs,V in D:
    e=[z[:3] for z in V[0][1]]
    for r in refs:
        a,p=matriz(r); b,q=matriz(e); d+=[(b[j,0]-a[i,0])*1000 for i,j in mir_eval.transcription.match_notes(a,p,b,q,onset_tolerance=.2,offset_ratio=None)]
d=np.array(d); print("antes del ajuste, ataques emparejados a menos de 200 ms:",len(d),"mediana %.1f media %.1f"%(np.median(d),d.mean()),"| tarde más de 50 ms:",int((d>50).sum()),"| pronto más de 50 ms:",int((d<-50).sum()))
