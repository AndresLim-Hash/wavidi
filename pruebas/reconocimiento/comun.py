import sys,re,csv,json; sys.path[:0]=[r"H:\Proyectos de IA\AudioToMidi\motor"]
sys.stdout.reconfigure(encoding="utf8")
from pathlib import Path
import numpy as np,torch,mir_eval,pretty_midi,soundfile as sf
torch.cuda.set_per_process_memory_fraction(.2); torch.set_num_threads(4)
from atm import base
from adtof_pytorch import FRAME_RNN_THRESHOLDS,PeakPicker,calculate_n_bins,create_frame_rnn_model,get_default_weights_path,load_pytorch_weights
from adtof_pytorch.audio import create_adtof_processor
B=Path(r"C:\Users\YinYan\AppData\Local\Temp\claude\s\188778973752\scratchpad\bs"); M=B.parent/"mej"
FAM=("bombo","caja","hat","tom","platos"); ADT=[0,1,3,2,4]
CL={**{p:0 for p in(35,36)},**{p:1 for p in(37,38,39,40)},**{p:2 for p in(42,44,46)},**{p:3 for p in(41,43,45,47,48,50)},**{p:4 for p in(49,51,52,53,55,57,59)}}
R=base.RAIZ/"vendor/MDBDrumsPlusPlus"; MAPA={Path(q["audio_path"]).stem:R/q["midi_path"] for q in csv.DictReader(open(R/"metadata.csv",encoding="utf8"))}
XML=Path(r"H:\Proyectos de IA\_datos\BeatShuffler\BeatShufflerData_D\IDMT-SMT-Drums\datos\annotation_xml")
def crudo(n):
    d=1.736 if "Disco" in n else 0.   # anotaciones de Disco corridas: comprobado solo con el audio (disco2.py)
    return sorted((x.start-d,x.pitch) for i in pretty_midi.PrettyMIDI(str(MAPA[n])).instruments for x in i.notes if x.start>=d)
def ref(n):
    if n.startswith("Music"): return [(t,CL[p]) for t,p in crudo(n) if p in CL]
    s=(XML/(re.sub(r"_MIX$","#MIX",n)+".xml")).read_text(encoding="utf8")
    return [(float(a),{"KD":0,"SD":1,"HH":2}[b]) for a,b in re.findall(r"<onsetSec>([\d.]+)</onsetSec>.*?<instrument>(\w+)<",s,re.S)]
def cuenta(r,e,n=5):
    c=np.zeros((n,3),int)
    for f in range(n):
        a=np.array(sorted(t for t,k in r if k==f)); b=np.array(sorted(t for t,k in e if k==f))
        c[f]=len(mir_eval.util.match_events(a,b,.05)) if len(a) and len(b) else 0,len(a),len(b)
    return c
F=lambda c:2*c[...,0]/np.maximum(1,c[...,1]+c[...,2])
UM=np.zeros(5); UM[ADT]=FRAME_RNN_THRESHOLDS
def picos(act,um=UM,n=5):
    d=PeakPicker(thresholds=[float(x) for x in um],fps=100).pick(np.ascontiguousarray(act,"float32"),labels=list(range(n)))[0]
    return [(t,f) for f,ts in d.items() for t in ts]
N=sorted(p.stem for p in (B/"wav").glob("*.wav")); GR={"MDB":[n for n in N if n.startswith("Music")],"acus":[n for n in N if n.startswith("Real")],"samp":[n for n in N if n.startswith("Wave")],"elec":[n for n in N if n.startswith("Techno")]}
REF={n:ref(n) for n in N}; PR=create_adtof_processor()
def espectro(x): # mono 44100 -> T x bins, igual que ADTOF
    return PR.apply_filterbank(PR.compute_stft(x.astype("float32"))).T
def carga(): return load_pytorch_weights(create_frame_rnn_model(calculate_n_bins()),get_default_weights_path()).cuda().eval()
def adtof(m,S):
    with torch.inference_mode(): a=m(torch.from_numpy(S[None,:,:,None]).float().cuda()).cpu().numpy()[0]
    y=np.zeros_like(a); y[:,ADT]=a; return y
def informe(nombre,E,n=5,fam=FAM):
    o=[]
    for g,ns in GR.items():
        c=sum(cuenta(REF[k],E[k]) for k in ns); o.append(f"{g} {F(c.sum(0)):.3f} ("+" ".join(f"{F(c[i]):.2f}" for i in range(5) if c[i,1])+")")
    print(nombre.ljust(26)," | ".join(o),flush=True)
