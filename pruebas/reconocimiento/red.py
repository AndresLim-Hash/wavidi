import torch,torch.nn as nn,torch.nn.functional as Fn,numpy as np
C=["kick","snare","rim","clap","tom","chh","ohh","ride","crash","cowbell","conga","bongo","shaker","tamb","wood","triangle","guiro","timbale","agogo"]
def nivel(S,ref=1.0):
    """Iguala el volumen de un espectro log10(1+m) (T x bins): los picos quedan siempre a la misma altura."""
    m=10.0**S.astype("float32")-1; p=np.percentile(m.max(1),99)+1e-6; return np.log10(1+m*(10**1.6*ref/p)).astype("float32")
class Oido(nn.Module):
    """Espectro + estado interno de ADTOF -> probabilidad de ataque de cada pieza en cada trama."""
    def __init__(s,bins=84,extra=125,n=len(C),d=128):
        super().__init__(); act=nn.ReLU
        s.cnn=nn.Sequential(nn.Conv2d(2,16,3,padding=1),nn.BatchNorm2d(16),act(),nn.MaxPool2d((1,3)),nn.Conv2d(16,32,3,padding=1),nn.BatchNorm2d(32),act(),nn.MaxPool2d((1,2)),nn.Conv2d(32,48,3,padding=1),nn.BatchNorm2d(48),act(),nn.MaxPool2d((1,2)))
        s.a=nn.Linear(48*(bins//3//2//2),d); s.b=nn.Linear(extra,d); s.drop=nn.Dropout(.15)
        s.t=nn.ModuleList([nn.Conv1d(d,d,5,padding=2*k,dilation=k) for k in(1,2,4,8,16)]); s.nr=nn.ModuleList([nn.GroupNorm(8,d) for _ in s.t]); s.sal=nn.Linear(d,n); nn.init.constant_(s.sal.bias,-4.)
    def forward(s,x,e,quita=None):
        dx=Fn.pad(x[:,1:]-x[:,:-1],(0,0,1,0)); h=s.cnn(torch.stack([x,dx],1)); h=s.a(h.permute(0,2,1,3).flatten(2)); e=s.b(e)
        if quita is not None: e=e*quita[:,None,None]
        h=torch.relu(h+e).transpose(1,2)
        for c,n in zip(s.t,s.nr): h=h+s.drop(torch.relu(n(c(h))))
        return s.sal(h.transpose(1,2))
def interno(m,S,lote=12):
    """Estado de la última GRU de ADTOF y sus salidas (125 valores por trama), para una lista de espectros iguales (N x T x bins)."""
    out=[]; g={}
    q=m.output_layer.register_forward_pre_hook(lambda _,i:g.__setitem__("h",i[0]))
    with torch.inference_mode():
        for i in range(0,len(S),lote):
            y=m(torch.from_numpy(np.stack(S[i:i+lote]))[...,None].float().cuda()); out.append(torch.cat([g["h"],torch.logit(y,1e-4)/4],2).float().cpu().numpy().astype("float16"))
    q.remove(); return np.concatenate(out)
