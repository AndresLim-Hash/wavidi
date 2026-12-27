"""Las notas de los tramos de MAESTRO que hay en datos/asap: rehace la elección de bajar_asap.py y corta cada MIDI por el mismo sitio.
Necesita maestro-v3.0.0-midi.zip descomprimido en datos/piano_separado/midi_zip. Escribe datos/piano_separado/notas.json"""
import csv, json, sys
from pathlib import Path
import numpy as np, soundfile as sf
R = Path(__file__).parents[2]; D = R / "datos/asap"; M = R / "datos/piano_separado/midi_zip/maestro-v3.0.0"; sys.path.insert(0, str(R / "motor"))
import transkun.Data as TD
A = json.load(open(D / "asap_annotations.json", encoding="utf-8")); csvm = list(csv.DictReader(open(M / "maestro-v3.0.0.csv", encoding="utf-8")))
dur = {r["audio_filename"]: float(r["duration"]) for r in csvm}; fila = {r["audio_filename"]: r for r in csvm}
nombre = lambda f: f["maestro_audio_performance"].replace("{maestro}/", "")
filas = [f for f in csv.DictReader(open(D / "metadata.csv", encoding="utf-8")) if f["maestro_audio_performance"] and len(A[f["midi_performance"]]["performance_beats"]) > 40]
filas = [f for f in filas if 60 < dur.get(nombre(f), 0) < 420]; por = {}
for f in filas: por.setdefault(f["composer"], []).append(f)
g = np.random.default_rng(1); [g.shuffle(v) for v in por.values()]; elegidas, obras = [], set()
while len(elegidas) < 50 and any(por.values()):
    for v in por.values():
        while v:
            f = v.pop()
            if f["title"] not in obras: obras.add(f["title"]); elegidas.append(f); break
def notas(midi, a, largo):                                   # pedal incluido, como lo aprende el modelo
    r = []
    for n in TD.parseMIDIFile(str(midi), extendSustainPedal=True):
        if n.end <= a or n.start >= a + largo: continue
        r.append([max(n.start - a, 0.0), min(n.end - a, largo), n.pitch, n.velocity, int(n.start >= a), int(n.end <= a + largo)])
    return r
def cuadra(x, sr, ns):                                       # desfase entre los ataques del MIDI y las subidas de energía
    h = sr // 100; e = np.log(np.convolve(x ** 2, np.ones(h) / h, "same")[::h] + 1e-6); d = np.maximum(0, np.diff(e, prepend=e[0])); t = np.zeros(len(d) + 200)
    for a, _, p, _, o, _ in ns:
        if p > 0 and o: t[int(a * 100) + 100] += 1
    c = [float((d * t[100 + k:100 + k + len(d)]).sum()) for k in range(-50, 51)]; k = int(np.argmax(c)); return -(k - 50) * 10, c[k] / (np.median(c) + 1e-9)
if __name__ == "__main__":
    S = {}
    for f in elegidas:
        w = D / f"{f['composer']}_{f['title']}.wav"
        if not w.exists(): print("falta", w.name); continue
        x, sr = sf.read(w, dtype="float32"); a = float(f["start"] or 0); r = fila[nombre(f)]; L = len(x) / sr
        p = [t for t in A[f["midi_performance"]]["performance_beats"] if t < L]; igual = json.load(open(w.with_suffix(".json")))["pulsos"] == p
        n = notas(M / r["midi_filename"], a, L); d, c = cuadra(x, sr, n)
        S[w.stem] = {"parte": r["split"], "notas": n}; print(f"{w.stem[:38]:38} {r['split']:10} {L:5.1f} s {sum(q[2] > 0 for q in n):4} notas; mismos pulsos {igual}; desfase {d} ms, pico {c:.1f}")
    json.dump(S, open(R / "datos/piano_separado/notas.json", "w")); print(len(S), {k: sum(v["parte"] == k for v in S.values()) for k in ("train", "validation", "test")})
