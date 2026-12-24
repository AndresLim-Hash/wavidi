"""Corregir la voz con la curva de CREPE. Ajuste elegido en 10 canciones y examinado en las otras 10 (y al revés)."""
import sys,pickle,itertools; from pathlib import Path; T=Path(__file__).parent
f=r"H:\Proyectos de IA\AudioToMidi\pruebas\medir.py"; src=Path(f).read_text(encoding="utf8"); src=src[:src.rindex("main()")]; sys.argv=["medir.py"]
exec(compile(src.replace("__file__",repr(f)),"medir","exec")); D=pickle.load(open(T/"ver_voz.pkl","rb")); K=pickle.load(open(T/"crepe.pkl","rb"))
def arregla(n,e,d,mt,mo):
    """d: adelanto ms; mt: cuánto pesa CREPE en el tono; mo: ventana para llevar el ataque al sitio donde la curva llega a la nota"""
    x,f0,per=K[n]; mid=69+12*np.log2(np.maximum(f0,1)/440); o=[]; N=len(mid)
    rms=np.array([np.sqrt(np.mean(x[max(0,k*160-160):k*160+160]**2)+1e-10) for k in range(N)]) if "r" not in CA.get(n,{}) else CA[n]["r"]; CA.setdefault(n,{})["r"]=rms
    for j,(a,b,p) in enumerate(e):
        q=p; i,k=int((a+.2*(b-a))*100),int((a+.85*(b-a))*100)+1; v=(per[i:k]>.5)&(np.abs(mid[i:k]-p)<1.5)
        if mt and v.sum()>=3 and v.mean()>.5: q=p+mt*(np.median(mid[i:k][v])-p)
        a2=a+d/1000
        if mo:
            t=int(round(a*100)); L=[t+s for s in range(-int(mo*100),int(mo*100)+1) if 1<=t+s<N-3]
            ok=lambda z:per[z]>.4 and abs(mid[z]-q)<.6
            c=[z for z in L if ok(z) and ok(z+1) and ok(z+2) and not ok(z-1)]
            if c: a2=min(c,key=lambda z:abs(z-t))/100+d/1000
        o.append((a2,max(b,a2+.03),q))
    return o
CA={}; CF=list(itertools.product((-20,-15,-10,-5,0),(0,.5,1),(0,.05,.08,.12)))
def nota(r,e): return [(puntuar(r[0],e)[k]+puntuar(r[1],e)[k])/2 for k in("F","Fc")]
TB=np.array([[nota(r,arregla(n,[z[:3] for z in V[0][1]],*c)) for n,r,V in D] for c in CF]); par=np.arange(len(D))%2; fin=np.zeros((len(D),2))
for k in(0,1): b=int(TB[:,par==k,0].mean(1).argmax()); print("elige",k,CF[b],TB[b,par==k].mean(0).round(4)); fin[par!=k]=TB[b,par!=k]
h=TB[CF.index((0,0,0))]; print("hoy",h.mean(0).round(4)," corregida",fin.mean(0).round(4),"mejora en",int((fin[:,0]>h[:,0]).sum()),"de",len(D))
for c in((-10,0,0),(-10,1,0),(-10,.5,0),(-10,0,.05),(-10,1,.08),(-15,0,0)): i=CF.index(c); print(c,TB[i].mean(0).round(4),"mejora en",int((TB[i,:,0]>h[:,0]).sum()))
