"""Marca las referencias cuyo tono escrito no es el que suena (solo con el audio): datos/diagnostico/dudosas.json"""
import json, numpy as np, soundfile as sf, librosa
from concurrent.futures import ProcessPoolExecutor
from analiza import D, octava
S = D.parent / "babyslakh_16k"
def mira(r):
    o = octava(r); x, sr = sf.read(S / r["cancion"] / f"stems/{r['pista']}.wav", dtype="float32", start=640000, frames=960000)
    C = librosa.amplitude_to_db(np.abs(librosa.cqt(x, sr=sr, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=88)), ref=np.max); v = {}
    for k in (-2, -1, 0, 1, 2):
        z = [C[p + o + k - 12, int((a + .03) * 62.5):int((a + .12) * 62.5) + 1].mean() for a, _, p, _ in r["notas"] if 0 <= p + o + k - 12 < 88 and a < 59]; v[k] = float(np.mean(z)) if z else -99
    return v
if __name__ == "__main__":
    R = [r for r in json.loads((D / "refs_crudas.json").read_text()) if not r["bateria"]]
    with ProcessPoolExecutor(5) as e: V = list(e.map(mira, R))
    mal = {}
    for r, v in zip(R, V):
        if v[0] < max(v[k] for k in (-2, -1, 1, 2)) or v[0] < -55: mal[f"{r['cancion']}/{r['pista']}"] = 1; print(r["cancion"][-2:], r["pista"], r["clase"], r["nombre"], len(r["notas"]), {k: round(x) for k, x in v.items()})
    print("notas descartadas", sum(len(r["notas"]) for r in R if f"{r['cancion']}/{r['pista']}" in mal), "de", sum(len(r["notas"]) for r in R)); (D / "dudosas.json").write_text(json.dumps(mal))
