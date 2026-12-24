"""Nombres con sonidos no oídos por ninguna red. Motor de antes y nuevo."""
import sys,json,importlib.util; from pathlib import Path; from collections import Counter; T=Path(__file__).parent; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor"); sys.stdout.reconfigure(encoding="utf8"); import numpy as np,mir_eval,soundfile as sf,torch; torch.cuda.set_per_process_memory_fraction(.15); torch.set_num_threads(2)
from atm import modelos as m; sp=importlib.util.spec_from_file_location("atm.modelos_antes",T/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v); v.__file__=m.__file__
GM={0:36,1:38,2:37,3:39,4:47,5:42,6:46,7:51,8:49,9:56,10:63,11:60,12:70,13:54,14:76,15:81,16:73,17:65,18:67}; N=("bombo caja aro palmas tom charles_c charles_a ride crash cencerro conga bongo shaker pandereta madera triangulo guiro timbal agogo").split(); TT=np.zeros((2,19,3),int)
P=int(sys.argv[1]); fs=sorted((T/"sint").glob("*.wav"))[P::3] if P>=0 else []
for f in fs:
    x,_=sf.read(f,always_2d=True,dtype="float32"); x=np.repeat(x,2,1).T; L=json.load(open(f.with_suffix(".json")))
    for i,mod in enumerate((v,m)):
        n=mod.bateria(x,44100).notas
        for k,g in GM.items():
            a=np.array(sorted(t for t,c in L if c==k)); b=np.array(sorted(z.inicio for z in n if z.tono==g)); TT[i,k]+=[len(mir_eval.util.match_events(a,b,.05)) if len(a) and len(b) else 0,len(a),len(b)]
if P>=0: np.save(T/f'sint_{P}.npy',TT); sys.exit()
TT=sum(np.load(T/f'sint_{q}.npy') for q in range(3))
F=lambda c:2*c[0]/max(1,c[1]+c[2])
for k,n in enumerate(N):
    if TT[0,k,1]: print(f"{n:10} {TT[0,k,1]:5} golpes  F {F(TT[0,k]):.2f} -> {F(TT[1,k]):.2f}")
print("total con el nombre exacto F %.3f -> %.3f"%(F(TT[0].sum(0)),F(TT[1].sum(0))))
