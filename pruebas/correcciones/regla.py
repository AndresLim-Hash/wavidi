import json,sys,numpy as np; from collections import Counter; from pathlib import Path
S=json.load(open(sys.argv[1])); B=Path(sys.argv[2])
CL={"cowbell":9,"conga":10,"bongo":11,"shaker":12,"tamb":14,"guiro":20,"triangle":18,"timbale":16}
J={47:([9,10,11,15,16,17,21],[9,10,11,15,16,17]),42:([12,14,18,20],[12,14,18,20])}; P=set(range(9,22))-{19}
def regla(g):
    r={}
    for L,(masa,nom) in J.items():
        q=np.array([h[2] for h in g if L in h[1]])
        if len(q)<4: continue
        if np.isin(q.argmax(1),masa).mean()>.5: r[L]=(nom[int(q[:,nom].mean(0).argmax())],len(q))
    return r
for modo in("solo","mezcla"):
    for c in CL:
        z=[s for s in S if s["c"]==c and s["modo"]==modo]; b=m=n=0
        for s in z:
            r=regla(s["g"]); n+=len(s["g"])
            for k,(q,x) in r.items(): b+=x*(q==CL[c]); m+=x*(q!=CL[c])
        print(modo,c.ljust(9),"golpes",n,"bien",b,"otra percusion",m)
sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor")
import torch
from atm import base
from adtof_pytorch import PeakPicker,FRAME_RNN_THRESHOLDS,LABELS_5
for f in sorted((B/"nom").glob("*.txt")):
    d=PeakPicker(thresholds=FRAME_RNN_THRESHOLDS,fps=100).pick(np.load(B/"adt"/(f.stem+".npy")),labels=LABELS_5)[0]; X=np.loadtxt(f,ndmin=2)
    g=[[t[0],[k for k,ts in d.items() if any(-.001<=a-t[0]<.03 for a in ts)],list(t[1:24])] for t in X]
    r=regla(g)
    if r: print("FALSO",f.stem,r)
print("baterias sin percusion: revisadas",len(list((B/"nom").glob("*.txt"))))
