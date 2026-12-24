"""Motor instalado, pieza a pieza y por familia, contra ADTOF solo. uso: piezas.py parte de"""
import sys; A_=sys.argv[1:]; exec(open(__file__.replace("piezas.py","comun.py"),encoding="utf8").read()); torch.set_num_threads(2); from atm import modelos as m; import pickle; Z=pickle.load(open(M/"tta.pkl","rb")); GG={**CL}
for n in N[int(A_[0])::int(A_[1])]:
    x,_=sf.read(B/"wav"/f"{n}.wav",always_2d=True,dtype="float32"); x=np.repeat(x,2,1).T if x.shape[1]==1 else x.T; q=m.bateria(x,44100).notas; a=cuenta(REF[n],picos(Z[n]["g0"])); b=cuenta(REF[n],[(z.inicio,GG[z.tono]) for z in q if z.tono in GG]); print("R",n,*a.ravel(),*b.ravel(),sum(z.tono not in GG for z in q),flush=True)
