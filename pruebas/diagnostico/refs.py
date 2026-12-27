"""Referencias de BabySlakh con la octava y el desfase comprobados en el audio de cada pista.  python refs.py -> datos/diagnostico/refs.json"""
import json, sys
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
import numpy as np, soundfile as sf, pretty_midi, yaml, librosa
R = Path(__file__).parents[2]; S = R / "datos/babyslakh_16k"; D = R / "datos/diagnostico"
DESDE, LARGO = 40, 60

def pista(a):
    d, s, i = a
    w, m = d / f"stems/{s}.wav", d / f"MIDI/{s}.mid"
    if not (w.exists() and m.exists()): return None
    x, sr = sf.read(w, dtype="float32", start=DESDE * 16000, frames=LARGO * 16000)
    if x.ndim > 1: x = x.mean(1)
    pm = pretty_midi.PrettyMIDI(str(m))
    n = sorted((q.start - DESDE, q.end - DESDE, q.pitch, q.velocity) for k in pm.instruments for q in k.notes if DESDE <= q.start < DESDE + LARGO - .1)
    if not n or np.abs(x).max() < 1e-4: return None
    r = dict(cancion=d.name, pista=s, clase=i["inst_class"], nombre=i["midi_program_name"], programa=i["program_num"], bateria=bool(i["is_drum"]), rms=float(np.sqrt((x ** 2).mean())), notas=n)
    o = librosa.onset.onset_strength(y=x, sr=sr, hop_length=160); t = np.array([q[0] for q in n])
    dsf = np.arange(-20, 21); pun = [np.mean(o[np.clip((t * 100 + k).round().astype(int), 0, len(o) - 1)]) for k in dsf]
    r["desfase_ms"] = int(dsf[int(np.argmax(pun))] * 10)
    if not r["bateria"]:
        c = librosa.amplitude_to_db(np.abs(librosa.cqt(x, sr=sr, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=88)), ref=np.max)  # 12..99
        v = {}
        for k in (-24, -12, 0, 12):
            z = [c[p + k - 12, int((a + .04) * 62.5):max(int((a + .04) * 62.5) + 1, int(min(b, a + .5) * 62.5))].mean() for a, b, p, _ in n if 0 <= p + k - 12 < 88 and int((a + .04) * 62.5) < c.shape[1]]
            v[k] = float(np.mean(z)) if z else -99.
        r["nivel_por_octava"] = v
    return r

if __name__ == "__main__":
    D.mkdir(exist_ok=True); T = []
    for d in sorted(S.iterdir()):
        for s, i in yaml.safe_load((d / "metadata.yaml").read_text())["stems"].items(): T.append((d, s, i))
    with ProcessPoolExecutor(5) as e: L = [r for r in e.map(pista, T) if r]
    (D / "refs_crudas.json").write_text(json.dumps(L))
    print(len(T), "pistas,", len(L), "con audio y notas en el tramo")
    for r in L: print(r["cancion"][-2:], r["pista"], r["clase"][:12].ljust(12), r["nombre"][:20].ljust(20), len(r["notas"]), "med", int(np.median([q[2] for q in r["notas"]])), "desf", r["desfase_ms"], {k: round(v) for k, v in r.get("nivel_por_octava", {}).items()})
