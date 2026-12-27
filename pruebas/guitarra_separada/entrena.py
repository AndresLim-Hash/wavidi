"""Afina guitar-gaps con guitarras separadas. Guarda en datos/guitarra_separada/pesos_NOMBRE.pth el paso que mejor sale en «elegir».   python entrena.py NOMBRE pasos ritmo [semilla]"""
import sys, time, copy
from examina import *
from piano_transcription_inference.models import Regress_onset_offset_frame_velocity_CRNN as Red
import torch.nn.functional as F
nom, pasos, lr = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]); rng = np.random.default_rng(int(sys.argv[4]) if len(sys.argv) > 4 else 0); torch.manual_seed(int(rng.integers(1 << 30)))
torch.cuda.set_per_process_memory_fraction(.6); S = 4; B = 5; T = S * 100 + 1; dev = "cuda"
Z = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "aprender").glob("*.npz")))]; print(len(Z), "mezclas", flush=True)
def lote():
    X, O, Q, M = [], np.zeros((B, T, 88), "f4"), np.zeros((B, T, 88), "f4"), np.zeros((B, T, 88), "f4"); t = np.arange(T) / 100
    for i in range(B):
        s, l, n = Z[rng.integers(len(Z))]; a = rng.uniform(0, max(.01, len(s) / 16000 - S)); k = int(a * 16000); r = rng.random()
        x = (s if r < .8 else l)[k:k + S * 16000].astype("f4") / 32768; x = np.pad(x, (0, S * 16000 - len(x))); X.append(x * 10 ** (rng.uniform(-10, 4) / 20))
        for o, f, p in n:
            o, f, p = o - k / 16000, f - k / 16000, int(p) - 21
            if f < 0 or o > S or not 0 <= p < 88: continue
            for w, u in ((O, o), (Q, f)):
                if -.05 < u < S + .05: w[i, :, p] = np.maximum(w[i, :, p], np.clip(1 - np.abs(t - u) / .05, 0, 1))
            M[i, (t >= o) & (t <= f), p] = 1
    return [torch.from_numpy(np.asarray(v, "f4")).to(dev) for v in (np.stack(X), O, Q, M)]
from numpy._core.multiarray import _reconstruct, scalar
with torch.serialization.safe_globals([(_reconstruct, "numpy.core.multiarray._reconstruct"), (scalar, "numpy.core.multiarray.scalar"), np.ndarray, np.dtype, *{type(np.dtype(d)) for d in ("f4", "f8", "i4", "i8", "u4", "u8", "?")}]):
    P0 = torch.load(m.MODELOS / "guitar-gaps.pth", map_location="cpu", weights_only=True)["model"]
red = Red(100, 88); print(red.load_state_dict(P0, strict=False)); red.to(dev); red.velocity_model.requires_grad_(False); red.bn0.requires_grad_(False)      # GuitarSet no trae intensidades: esa parte no se toca
def exacta(q):                                              # la GRU rápida de la gráfica no admite bfloat16: en ese formato va cien veces más lenta
    f = q.forward
    def g(x):
        with torch.autocast("cuda", enabled=False): return f(x.float())
    q.forward = g
[exacta(q) for q in red.modules() if isinstance(q, torch.nn.GRU)]
import piano_transcription_inference.models as pm, types                  # su dropout «inplace» impide calcular el gradiente
pm.F = types.SimpleNamespace(**{**vars(F), "dropout": lambda x, p=.5, training=True, inplace=False: F.dropout(x, p, training)})
EL = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "elegir").glob("*.npz")))]
@torch.inference_mode()
def rapido(j):                                              # examen rápido: solo ataques, sin consenso, para elegir el paso
    red.eval(); c = 0
    for z in EL:
        x = z[j].astype("f4") / 32768; n = len(x) / 16000; q = 160000; X = torch.from_numpy(np.pad(x, (0, -len(x) % q)).reshape(-1, q)).to(dev)
        with torch.autocast("cuda", torch.bfloat16): o = torch.cat([red(v)["reg_onset_output"].float()[:, :1000] for v in X.split(4)]).flatten(0, 1)
        v = torch.nn.functional.max_pool1d(o.T[None], 5, 1, 2)[0].T; t, k = torch.nonzero((o == v) & (o > .3), as_tuple=True); c = c + cuenta(z[2], [(a / 100, a / 100 + .1, b + 21) for a, b in zip(t.tolist(), k.tolist()) if a / 100 < n])
    return f1(c)
opt = torch.optim.AdamW([p for p in red.parameters() if p.requires_grad], lr=lr, weight_decay=1e-3); mejor = -1; t0 = time.time(); pe = []
def entrenando():
    red.train(); [q.eval() for q in red.modules() if isinstance(q, torch.nn.modules.batchnorm._BatchNorm)]; red.velocity_model.eval()
for i in range(pasos + 1):
    if i % 250 == 0:
        sal = D / f"_{nom}.pth"; torch.save({"model": {k: v.cpu() for k, v in red.state_dict().items()}}, sal); a, b = rapido(0), rapido(1)
        print(f"{i} perdida {np.mean(pe[-500:]) if pe else 0:.4f} separada {a:.4f} limpia {b:.4f} {time.time() - t0:.0f} s", flush=True)
        if a > mejor: mejor = a; sal.replace(D / f"pesos_{nom}.pth")
    entrenando(); [g.update(lr=lr * min(1, (i + 1) / 200) * max(.05, 1 - i / pasos)) for g in opt.param_groups]
    opt.zero_grad()
    for _ in range(2):
        x, O, Q, M = lote()
        with torch.autocast("cuda", torch.bfloat16): r = red(x)
        h = lambda y, z: F.binary_cross_entropy(y.float()[:, :T].clamp(1e-6, 1 - 1e-6), z[:, :y.shape[1]]); L = h(r["reg_onset_output"], O) + h(r["reg_offset_output"], Q) + h(r["frame_output"], M); (L / 2).backward(); pe.append(L.item())
    torch.nn.utils.clip_grad_norm_(red.parameters(), 1.); opt.step()
    if i in (20, 99): print(i, f"{time.time() - t0:.0f} s, pico {torch.cuda.max_memory_allocated() / 2**30:.1f} GB, perdida {np.mean(pe[-40:]):.4f}", flush=True)
print("mejor", round(mejor, 4), flush=True)
