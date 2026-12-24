import sys; sys.path.insert(0,r"H:\Proyectos de IA\AudioToMidi\motor")
import re,numpy as np,torch,tempfile,json; from pathlib import Path; from collections import Counter,defaultdict
torch.cuda.set_per_process_memory_fraction(.15)
import soundfile as sf
from atm import base, modelos as m
from adtof_pytorch import FRAME_RNN_THRESHOLDS,LABELS_5,PeakPicker,calculate_n_bins,create_frame_rnn_model,get_default_weights_path,load_audio_for_model,load_pytorch_weights
red=load_pytorch_weights(create_frame_rnn_model(calculate_n_bins()),get_default_weights_path()).cuda().eval()
def adtof(x):
    with tempfile.TemporaryDirectory() as t:
        w=Path(t)/"b.wav"; sf.write(w,x.T,44100,subtype="FLOAT"); y=load_audio_for_model(str(w)).cuda()
    with torch.inference_mode(): a=red(y).cpu().numpy()
    return PeakPicker(thresholds=FRAME_RNN_THRESHOLDS,fps=100).pick(a,labels=LABELS_5)[0]
def inicios(x):  # flujo espectral: referencia aproximada de los ataques del loop solo
    s=np.abs(torch.stft(torch.from_numpy(x.mean(0)),1024,441,window=torch.hann_window(1024),return_complex=True).numpy()); s=np.log1p(100*s/s.max())
    f=np.maximum(0,s[:,2:]-s[:,:-2]).mean(0); u=.25*np.percentile(f,99)
    return [(i+1)/100 for i in range(3,len(f)-3) if f[i]>u and f[i]==f[i-3:i+4].max()]
CL={"cowbell":9,"conga":10,"bongo":11,"shaker":12,"tamb":14,"guiro":20,"triangle":18,"timbale":16}
NOM="Kick Snare Clap Rim Tom CH OH Ride Crash Cowbell Conga Bongo Shaker Perc Tamb Wood Timbale Agogo Triang Snap Guiro World Fx".split()
fs=defaultdict(list)
for p in (Path.home()/"Documents/Splice/Samples/packs").rglob("*.wav"):
    k=[c for c in CL if c in p.stem.lower()]
    if len(k)==1 and "loop" in str(p).lower() and "one" not in p.stem.lower():
        try:
            if 2e5<p.stat().st_size<8e6: fs[k[0]].append(p)
        except OSError: pass
bat=[base.cargar_audio(f)[:,:44100*12] for f in sorted((base.RAIZ/"vendor/MDBDrumsPlusPlus/audio").glob("*.wav")) if re.search("Rock|Britpop|Disco|Reggae",f.stem)][:4]
S=[]
for c,ps in fs.items():
    ps=sorted(ps)[::max(1,len(ps)//14)][:14]
    for i,p in enumerate(ps):
        x=base.cargar_audio(p)[:,:44100*12]; ref=inicios(x)
        for modo in ("solo","mezcla"):
            y=x
            if modo=="mezcla":
                b=bat[i%len(bat)][:,:x.shape[1]]; y=x[:,:b.shape[1]]; y=b/np.sqrt((b**2).mean())+0.5*y/np.sqrt((y**2).mean()+1e-9); y=(y*.9/np.abs(y).max()).astype("float32")
            d=adtof(y); ev=sorted((t,k) for k,ts in d.items() for t in ts); g=[]
            for t,k in ev:
                if g and t-g[-1][0]<.03: g[-1][1].append(k)
                else: g.append([t,[k]])
            if not g: S.append(dict(c=c,modo=modo,f=p.stem,ref=len(ref),hit=0,g=[])); continue
            pr=m._nombrar(y,44100,[a for a,_ in g]); hit=sum(any(abs(a-r)<.05 for a,_ in g) for r in ref)
            S.append(dict(c=c,modo=modo,f=p.stem,ref=len(ref),hit=hit,g=[[a,k,[float(v) for v in q[:23]],bool(any(abs(a-r)<.05 for r in ref))] for (a,k),q in zip(g,pr)]))
json.dump(S,open(sys.argv[1],"w"))
for modo in ("solo","mezcla"):
    print(modo)
    for c in fs:
        z=[s for s in S if s["c"]==c and s["modo"]==modo]; q=[(h[1],int(np.argmax(h[2])),max(h[2])) for s in z for h in s["g"] if h[3]]
        print(f" {c:9} loops {len(z):2} ataques {sum(s['ref'] for s in z):4} localizados {sum(s['hit'] for s in z)/max(1,sum(s['ref'] for s in z)):.2f} | bien {sum(a==CL[c] for _,a,_ in q)/max(1,len(q)):.2f} |",Counter(NOM[a] for _,a,_ in q).most_common(6),"adtof",Counter(k for a,_,_ in q for k in a).most_common(3))
