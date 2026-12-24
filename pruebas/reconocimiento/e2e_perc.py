"""Motor de antes contra motor nuevo con loops de percusión de packs reservados. uso: e2e_perc.py parte de"""
import sys,json,importlib.util; from pathlib import Path; from collections import defaultdict; T=Path(__file__).parent; parte,de=int(sys.argv[1]),int(sys.argv[2])
sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor"); sys.stdout.reconfigure(encoding="utf8"); import numpy as np,mir_eval,soundfile as sf,torch; torch.cuda.set_per_process_memory_fraction(.12); torch.set_num_threads(2)
from atm import modelos as m; sp=importlib.util.spec_from_file_location("atm.modelos_antes",T/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v); v.__file__=m.__file__
J=json.load(open(T/"loops/ref.json")); G={"cowbell":{56,67},"conga":{63},"bongo":{60},"shaker":{70},"tamb":{54}}; FA={36:0,38:1,39:1,37:1,42:2,46:2,47:3,49:4,51:4}
O=[]
for k in [k for k in sorted(J) if k.split("_")[0] in G][parte::de]:
    c,i,modo=k.split("_"); x,_=sf.read(T/"loops"/f"{k}.wav",always_2d=True,dtype="float32"); x=np.repeat(x,2,1).T if x.shape[1]==1 else x.T; r=np.array(sorted(J[k]["r"])); fila=[c,modo]
    for mod in(v,m):
        n=mod.bateria(x,44100).notas; g=np.array(sorted(z.inicio for z in n if z.tono in G[c])); ok=len(mir_eval.util.match_events(r,g,.05)) if len(g) and len(r) else 0
        otra=sum(z.tono not in G[c] for z in n); bt=[0,0,0]
        if modo=="mezcla":
            for f in range(5):
                a=np.array(sorted(t for t,q in J[k]["b"] if q in FB and FB[q]==f)) if (FB:={**FA,35:0,40:1,44:2,41:3,43:3,45:3,48:3,50:3,52:4,53:4,55:4,57:4,59:4}) else 0; b=np.array(sorted(z.inicio for z in n if FA.get(z.tono)==f)); bt[0]+=len(mir_eval.util.match_events(a,b,.05)) if len(a) and len(b) else 0; bt[1]+=len(a); bt[2]+=len(b)
        fila+=[ok,len(r),len(g),otra,*bt]
    O.append(fila); print("R",*fila,flush=True)
