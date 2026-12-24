import sys; fase=sys.argv[2]; sys.argv=sys.argv[:2]
exec(open(sys.argv[1]+r"\evaluar2.py",encoding="utf8").read().split("# Desfase")[0])
sys.stdout.reconfigure(encoding="utf8"); from collections import Counter
NOM="Kick Snare Clap Rim Tom CH OH Ride Crash Cowbell Conga Bongo Shaker Perc Tamb Wood Timbale Agogo Triang Snap Guiro World Fx".split()
def unir(e):
    s=[]
    for t,f in sorted(e):
        if s and t-s[-1][0]<.03: s[-1][1].add(f)
        else: s.append([t,{f}])
    return s
if fase=="1":
    for n,p in P.items(): (T/"ons"/f"{n}.txt").write_text("\n".join(f"{t:.4f}" for t,_ in unir(picos(p["a"],um_a))))
else:
    G={1:{"caja":(1,),"palmas":(2,),"aro":(3,)},2:{"cerrado":(5,),"abierto":(6,)},4:{"ride":(7,),"crash":(8,)}}
    SUB={42:"cerrado",44:"cerrado",46:"abierto",51:"ride",53:"ride",59:"ride",49:"crash",52:"crash",55:"crash",57:"crash",37:"aro",39:"palmas",38:"caja",40:"caja"}
    M=Counter(); nuevo=Counter(); tot=0; H=[]
    for n,p in P.items():
        E=unir(picos(p["a"],um_a)); X=np.loadtxt(T/"nom"/f"{n}.txt",ndmin=2)
        tot+=len(E)
        for (t,fs),x in zip(E,X):
            c=x[1:24]; k=int(c.argmax())
            if k>=9 and c[k]>.5: nuevo[(NOM[k],n[:4])]+=1
        if not n.startswith("Music"): continue
        R=[(x.start,x.pitch) for i in pretty_midi.PrettyMIDI(str(MAPA[n])).instruments for x in i.notes]
        for t,q in R:
            if q not in SUB: continue
            f=CL[q]; c=[(abs(u-t),i) for i,(u,fs) in enumerate(E) if f in fs and abs(u-t)<.05]
            if not c: continue
            i=min(c)[1]; v={a:max(X[i,1+z] for z in b) for a,b in G[f].items()}
            H.append((n,f,SUB[q],v)); M[(f,SUB[q],max(v,key=v.get))]+=1
    for f in G:
        print(FAM[f])
        for r in G[f]: print("  real",r,{a:M[(f,r,a)] for a in G[f]})
    print("golpes",tot,"| llamados percusión (>0,5) en material sin ella:",sum(nuevo.values()),nuevo.most_common(12))
    import collections
    for n in sorted({h[0] for h in H}):
        z=[h for h in H if h[0]==n and h[1]==4]; y=[h for h in H if h[0]==n and h[1]==2 and h[2]=="abierto"]
        if z: print("  ",n[11:-5],"platos",len(z),"ok",sum(max(h[3],key=h[3].get)==h[2] for h in z), Counter(h[2] for h in z),"| abiertos",len(y),"ok",sum(max(h[3],key=h[3].get)=="abierto" for h in y))
