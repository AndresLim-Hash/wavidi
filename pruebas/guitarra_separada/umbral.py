"""Barre el listón de ataque con el motor completo. Solo la guitarra separada.
    python umbral.py elegir|examen|limpia (examen sin separar)|canciones PESOS NOMBRE listones...    (canciones: guarda NOMBRE@listón para canciones.py resumen)"""
import json; from examina import *
from piano_transcription_inference.inference import PianoTranscription as PT
que, pesos, nom = sys.argv[1:4]; us = [float(u) for u in sys.argv[4:]]; pon(pesos); O = D / "canciones"; tot = {u: 0 for u in us}; orig = PT.transcribe; memo = {}
carga_ = torch.load; cache = {}; torch.load = lambda p, **k: cache.setdefault(str(p), None) or cache.update({str(p): carga_(p, **k)}) or cache[str(p)]      # los pesos se leen una vez
def transcribe(s, x, _):                                     # la red se pasa una vez por audio; el listón se aplica después
    k = (len(x), float(np.abs(x).sum()))
    if k not in memo: memo[k] = orig(s, x, None)["output_dict"]
    return {"output_dict": memo[k], "est_note_events": m._eventos(s, memo[k], s.onset_threshold)}
PT.transcribe = transcribe; CAR = "limpia" if que == "limpia" else "sep"; que = "examen" if que == "limpia" else que
fs = sorted(O.glob("*.npy")) if que == "canciones" else sorted((D / que).glob("*.npz"))[:: 2 if que == "elegir" else 1]
for f in fs:
    memo.clear(); z = None if que == "canciones" else np.load(f); x, sr = (np.load(f).astype(np.float32), 44100) if z is None else (np.stack([z[CAR].astype(np.float32) / 32768] * 2), 16000)
    for u in us:
        p = m.alta_resolucion(x, sr, "guitarra", onset=u).notas
        if z is None: (O / f"{f.stem}_{nom}@{u}.json").write_text(json.dumps([[q.inicio, q.fin, q.tono, q.vel] for q in p]))
        else: tot[u] = tot[u] + cuenta(z["notas"], [(q.inicio, q.fin, q.tono) for q in p])
if que != "canciones": [print(que, nom, u, f"F1 {f1(c):.4f} P {c[0] / c[2]:.3f} R {c[0] / c[1]:.3f}", flush=True) for u, c in tot.items()]
