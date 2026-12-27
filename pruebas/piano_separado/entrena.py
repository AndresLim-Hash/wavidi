"""Afina Transkun con pianos separados. Guarda en datos/piano_separado/pesos_NOMBRE.pt el paso que mejor sale en «elegir».
    python entrena.py NOMBRE pasos ritmo [cada cuánto se examina] [e]      (e: añade los pianos de electricos.py, el 45 % de los trozos)"""
import sys, time
from examina import *
import moduleconf, soxr, transkun, transkun.Data as TD, transkun.ModelTransformer as MT
TD.print = MT.print = lambda *a, **k: None                  # avisa de cada par de notas que cae en el mismo cuadro
nom, pasos, lr = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]); CADA = int(sys.argv[4]) if len(sys.argv) > 4 else 250
torch.cuda.set_per_process_memory_fraction(.8); rng = np.random.default_rng(0); torch.manual_seed(0); S = 16.0; B = 4; ACU = 1; dev = "cuda"
Z = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "aprender").glob("*.npz")))]; print(len(Z), "mezclas", sum(not len(z[2]) for z in Z), "sin piano", flush=True)
ELE = "e" in sys.argv[5:]; ZE = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "aprender_e").glob("*.npz")))] if ELE else []; print(len(ZE), "mezclas con otros pianos", flush=True)
EL = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "elegir").glob("*.npz")))]
ELE = [(z["sep"], z["limpia"], z["notas"]) for z in map(np.load, sorted((D / "elegir_e").glob("*.npz")))] if ELE else []
base = Path(transkun.__file__).parent / "pretrained"; cm = moduleconf.parseFromFile(str(base / "2.0.conf")); red = cm["Model"].module.TransKun(conf=cm["Model"].config).to(dev)
ck = torch.load(base / "2.0.pt", map_location="cpu", weights_only=True); print(red.load_state_dict(ck.get("best_state_dict", ck.get("state_dict")), strict=False))
SR = 22050; n44 = int(S * 44100)
def trozo():
    e = bool(ZE) and rng.random() < .45; q = ZE if e else Z; s, l, n = q[rng.integers(len(q))]; a = rng.uniform(0, s.shape[1] / SR - S); k = int(a * SR); a = k / SR
    x = (s if rng.random() < (.65 if e else .8) or not len(n) else np.stack([l, l]))[:, k:k + int(S * SR)].astype("f4") / 32768
    x = soxr.resample(x.T, SR, 44100, "HQ"); x = np.pad(x[:n44], ((0, max(0, n44 - len(x))), (0, 0)))
    r = [TD.Note(max(q[0] - a, 0.), min(q[1] - a, S), int(q[2]), int(q[3]), bool(q[4]) and q[0] >= a, bool(q[5]) and q[1] < a + S) for q in n.astype(float) if q[1] > a + .001 and q[0] < a + S - .001]
    return x, [q for q in sorted(r, key=lambda q: (q.start, q.end, q.pitch)) if q.end > q.start]
@torch.inference_mode()
def rapido(j=0, EL=EL):
    red.eval(); c = 0
    for z in EL:
        x = z[j].astype("f4") / 32768; x = x if x.ndim == 2 else np.stack([x, x]); ev = red.transcribe(torch.from_numpy(np.ascontiguousarray(soxr.resample(x.T, SR, 44100, "HQ"))).float().to(dev), discardSecondHalf=False)
        c = c + cuenta(refs(z[2]), [(e.start, e.end, e.pitch) for e in ev if e.pitch > 0])
    torch.cuda.empty_cache(); return c
fijos = [p for p in red.parameters() if p.ndim < 2]; opt = torch.optim.AdamW([{"params": [p for p in red.parameters() if p.ndim > 1]}, {"params": fijos, "weight_decay": 0.}], lr=lr, weight_decay=1e-4); mejor = -1; pe = []; t0 = time.time()
for i in range(pasos + 1):
    if i % CADA == 0 and i + 1 >= CADA:
        c = rapido(); d = rapido(0, ELE) if ELE else None
        if ELE: print(f"   otros pianos, separados {f1(d):.4f}, limpios {f1(rapido(1, ELE)):.4f}; de concierto {f1(c):.4f}"); c = c + d
        print(f"{i} perdida {np.mean(pe[-400:]) if pe else 0:.2f} separada F1 {f1(c):.4f} P {c[0] / c[2]:.3f} R {c[0] / c[1]:.3f} {time.time() - t0:.0f} s", flush=True)
        if f1(c) > mejor: mejor = f1(c); torch.save({"state_dict": {k: v.half() if v.is_floating_point() else v for k, v in ((k, v.detach().cpu().clone()) for k, v in red.state_dict().items())}}, D / f"pesos_{nom}.pt")
    if i == pasos: break
    red.train(); [g.update(lr=lr * min(1, (i + 1) / 100) * max(.05, 1 - i / pasos)) for g in opt.param_groups]; opt.zero_grad()
    for _ in range(ACU):
        q = [trozo() for _ in range(B)]; L = -red.log_prob(torch.from_numpy(np.stack([a for a, _ in q])).to(dev), [b for _, b in q]).sum(-1).mean()
        if torch.isfinite(L): (L / 50 / ACU).backward(); pe.append(L.item() / S)
    no = torch.nn.utils.clip_grad_norm_(red.parameters(), 20.)
    if torch.isfinite(no): opt.step()
    if i in (3, 20, 99): print(i, f"{time.time() - t0:.0f} s, pico {torch.cuda.max_memory_allocated() / 2**30:.1f} GB, perdida {np.mean(pe[-40:]):.2f}, gradiente {no:.0f}", flush=True)
c = rapido(1); print("mejor", round(mejor, 4), f"limpia al final {f1(c):.4f}", flush=True)
