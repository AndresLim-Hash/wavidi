"""Batería real + guitarra + voz a 44,1 kHz -> separador -> motor de antes y nuevo. uso: mixr.py separa | mide parte de"""
import sys; A=sys.argv[1:]; exec(open(__file__.replace("mixr.py","comun.py"),encoding="utf8").read()); VC=base.RAIZ.parent/"VocalChief/data"; torch.set_num_threads(2)
from atm import modelos as m; ns=GR["MDB"][::2]
if A[0]=="separa":
    torch.cuda.set_per_process_memory_fraction(.4); g=sorted((VC/"guitarset/audio_mono-mic").glob("*comp_mic.wav"))[5::13]; vz=sorted((VC/"vocadito/Audio").glob("*.wav"))[1::3]; nz=lambda x:x/np.sqrt((x**2).mean()+1e-9)
    for i,n in enumerate(ns):
        x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True,dtype="float32"); x=x.mean(1)[:44100*30]; L=len(x); y=nz(x)+.8*nz(np.resize(base.cargar_audio(g[i%len(g)]).mean(0),L))+.7*nz(np.resize(base.cargar_audio(vz[i%len(vz)]).mean(0),L)); y=(y/np.abs(y).max()*.9).astype("float32")
        sf.write(M/"mixr"/f"{n}.wav",m.separar(np.stack([y,y]))["drums"].T,44100,subtype="FLOAT"); print(n,flush=True)
else:
    import importlib.util; sp=importlib.util.spec_from_file_location("atm.modelos_antes",M/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v); v.__file__=m.__file__; FB={**CL}
    for n in ns[int(A[1])::int(A[2])]:
        x,_=sf.read(M/"mixr"/f"{n}.wav",always_2d=True,dtype="float32"); r=[z for z in REF[n] if z[0]<len(x)/44100-.05]; print("R",n[11:-5],*(q for mod in(v,m) for q in cuenta(r,[(z.inicio,FB[z.tono]) for z in mod.bateria(x.T,44100).notas if z.tono in FB]).ravel()),flush=True)
