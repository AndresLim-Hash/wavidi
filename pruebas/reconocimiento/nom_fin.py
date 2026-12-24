"""Nombres exactos en las 23 piezas de MDB: motor de antes y motor instalado. Cada golpe cuenta como acierto solo con su nombre. uso: nom_fin.py parte de | -1"""
import sys; A_=sys.argv[1:]; exec(open(__file__.replace("nom_fin.py","comun.py"),encoding="utf8").read()); torch.set_num_threads(2); from atm import modelos as m; import importlib.util
sp=importlib.util.spec_from_file_location("atm.modelos_antes",M/"modelos_antes.py"); v=importlib.util.module_from_spec(sp); sp.loader.exec_module(v); v.__file__=m.__file__
RN={38:38,40:38,37:37,42:42,44:42,46:46,51:51,53:51,59:51,49:49,52:49,55:49,57:49}; NO={38:"caja",37:"aro",42:"charles cerrado",46:"charles abierto",51:"ride",49:"crash"}
if A_[0]=="-1":
    X=sum(np.load(M/f"nf_{p}.npy") for p in range(3)); f=lambda c:2*c[0]/max(1,c[1]+c[2])
    for k,n in enumerate(NO.values()): print(f"{n:16} {X[0,k,1]:5} golpes | antes bien {X[0,k,0]:4}, de más {X[0,k,2]-X[0,k,0]:4}, F {f(X[0,k]):.2f} | ahora bien {X[1,k,0]:4}, de más {X[1,k,2]-X[1,k,0]:4}, F {f(X[1,k]):.2f}")
    sys.exit()
X=np.zeros((2,6,3),int)
for n in GR["MDB"][int(A_[0])::int(A_[1])]:
    x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True,dtype="float32"); x=np.repeat(x,2,1).T if x.shape[1]==1 else x.T; r=crudo(n)
    for i,mod in enumerate((v,m)):
        q=mod.bateria(x,44100).notas
        for k,g in enumerate(NO): a=np.array(sorted(t for t,p in r if RN.get(p)==g)); b=np.array(sorted(z.inicio for z in q if z.tono==g)); X[i,k]+=[len(mir_eval.util.match_events(a,b,.05)) if len(a) and len(b) else 0,len(a),len(b)]
np.save(M/f"nf_{A_[0]}.npy",X)
