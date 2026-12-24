"""Piezas que suenan a la vez dentro de una familia: ¿conviene añadirlas como golpe aparte cuando la red las oye claras?"""
import pickle,sys; from pathlib import Path; T=Path(__file__).parent; sys.stdout.reconfigure(encoding="utf8"); sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor"); import numpy as np,mir_eval; from atm import oido
O=[o for f in sorted(T.glob("rn_?.pkl")) for o in pickle.load(open(f,"rb"))]; FA={36:(0,),38:(1,2,3),42:(5,6),47:(4,),49:(7,8)}
def cuenta(sal,ref,k): a=np.array(sorted(t for t,c in ref if c==k)); b=np.array(sorted(t for t,c in sal if c==k)); return np.array([len(mir_eval.util.match_events(a,b,.05)) if len(a) and len(b) else 0,len(a),len(b)])
N={1:"caja",2:"aro",3:"palmas",5:"cerrado",6:"abierto",7:"ride",8:"crash"}
for extra in (9,.8,.65,.5,.4,.3):
    R={}
    for g,_,ref,q in O:
        if not q: continue
        s=[]
        for t,p in q["n"]:
            w=oido.cerca(q["red"].astype("float32"),t); f=FA[p]; m=max(f,key=lambda k:w[k]); s.append((t,m)); s+=[(t,k) for k in f if k!=m and w[k]>extra and p in(38,49)]
        for k in N: R[g,k]=R.get((g,k),0)+cuenta(s,ref,k)
    print("añadir si >",extra," | ".join(f"{g}: "+" ".join(f"{N[k]} {2*R[g,k][0]/max(1,R[g,k][1]+R[g,k][2]):.2f}" for k in N if R[g,k][1]) for g in("MDB","sint")))
