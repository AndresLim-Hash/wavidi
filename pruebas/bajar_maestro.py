"""Extrae del zip oficial de MAESTRO v3 unas pocas piezas del conjunto de test (peticiones HTTP parciales)."""
import csv, io, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from remotezip import RemoteZip
URL = "https://storage.googleapis.com/magentadata/datasets/maestro/v3.0.0/maestro-v3.0.0.zip"
dest = Path(__file__).parents[1] / "datos/maestro"; dest.mkdir(parents=True, exist_ok=True)
with RemoteZip(URL) as z:
    filas = list(csv.DictReader(io.TextIOWrapper(z.open("maestro-v3.0.0/maestro-v3.0.0.csv"), "utf-8")))
test = sorted((f for f in filas if f["split"] == "test" and 120 < float(f["duration"]) < 260), key=lambda f: f["audio_filename"])
elegidas = test[:: max(1, len(test) // 5)][:5]
def bajar(f):
    with RemoteZip(URL) as z:
        for k in ("audio_filename", "midi_filename"):
            (dest / Path(f[k]).name).write_bytes(z.read("maestro-v3.0.0/" + f[k]))
    return f["canonical_title"], f["duration"]
with ThreadPoolExecutor(5) as ex:
    for r in ex.map(bajar, elegidas): print(*r)
