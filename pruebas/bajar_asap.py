"""Pianos de MAESTRO con los pulsos anotados en ASAP: tramos de 75 s de interpretaciones variadas, en mono a 22 kHz (peticiones HTTP parciales).

Las anotaciones (asap_annotations.json y metadata.csv) salen de github.com/CPJKU/asap-dataset. Uso no comercial (CC BY-NC-SA 4.0)."""
import csv, io, json, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np, soundfile as sf, soxr
from remotezip import RemoteZip
URL = "https://storage.googleapis.com/magentadata/datasets/maestro/v3.0.0/maestro-v3.0.0.zip"
D = Path(__file__).parents[1] / "datos/asap"; SR = 22050; LARGO = 75.0
A = json.load(open(D / "asap_annotations.json", encoding="utf-8"))
filas = [f for f in csv.DictReader(open(D / "metadata.csv", encoding="utf-8")) if f["maestro_audio_performance"] and len(A[f["midi_performance"]]["performance_beats"]) > 40]
with RemoteZip(URL) as z:
    dur = {r["audio_filename"]: float(r["duration"]) for r in csv.DictReader(io.TextIOWrapper(z.open("maestro-v3.0.0/maestro-v3.0.0.csv"), "utf-8"))}
nombre = lambda f: f["maestro_audio_performance"].replace("{maestro}/", "")
filas = [f for f in filas if 60 < dur.get(nombre(f), 0) < 420]
por: dict[str, list] = {}
for f in filas: por.setdefault(f["composer"], []).append(f)
g = np.random.default_rng(1); [g.shuffle(v) for v in por.values()]
elegidas, obras = [], set()
while len(elegidas) < int(sys.argv[1] if len(sys.argv) > 1 else 24) and any(por.values()):  # por turnos, un compositor cada vez y sin repetir obra
    for v in por.values():
        while v:
            f = v.pop()
            if f["title"] not in obras: obras.add(f["title"]); elegidas.append(f); break
def bajar(f):
    s = D / f"{f['composer']}_{f['title']}.wav"
    if not s.exists():
        with RemoteZip(URL) as z: x, sr = sf.read(io.BytesIO(z.read("maestro-v3.0.0/" + nombre(f))), dtype="float32")
        a = int(float(f["start"] or 0) * sr); x = x[a:a + int(LARGO * sr)].mean(1); x = soxr.resample(x, sr, SR); sf.write(s, x, SR)
    d = sf.info(s).duration; k = A[f["midi_performance"]]
    json.dump({"pulsos": [t for t in k["performance_beats"] if t < d], "fuertes": [t for t in k["performance_downbeats"] if t < d]}, open(s.with_suffix(".json"), "w"))
    return s.name
with ThreadPoolExecutor(6) as ex:
    for r in ex.map(bajar, elegidas): print(r, flush=True)
