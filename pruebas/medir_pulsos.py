"""Mide la detección de pulsos: pianos con pulso anotado (ASAP, ver bajar_asap.py) y guitarras con el tempo en el nombre (GuitarSet).

    python medir_pulsos.py            pasa el detector una vez (lo guarda en datos/asap/activaciones.pkl) y compara sin y con limpiar_pulsos
"""
import json, pickle, re, sys, warnings
from pathlib import Path
import numpy as np
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8"); warnings.filterwarnings("ignore")
from atm import base, midi
A = R / "datos/asap"; CACHE = A / "activaciones.pkl"; GUIT = R.parent / "VocalChief/data/guitarset/audio_mono-mic"


def activaciones():
    import torch; from beat_this.inference import Audio2Frames
    if torch.cuda.is_available(): torch.cuda.set_per_process_memory_fraction(.25)
    m = Audio2Frames(checkpoint_path=str(base.MODELOS / "beat_this-final0.ckpt"), device=base.dispositivo()); sal = []
    fs = [("piano", j.with_suffix(".wav"), 75) for j in sorted(A.glob("*_*.json")) if j.with_suffix(".wav").exists()] + [("guitarra", f, 30) for f in sorted(GUIT.glob("*.wav"))[1::5]]
    for g, f, tope in fs:
        x = base.cargar_audio(f)[:, :44100 * tope]; b, d = m(x.T, 44100)
        sal.append((g, f.name, x.shape[1] / 44100, b.cpu().numpy(), d.cpu().numpy(), json.load(open(f.with_suffix(".json")))["pulsos"] if g == "piano" else float(re.search(r"-(\d+)-", f.name)[1])))
    pickle.dump(sal, open(CACHE, "wb")); return sal


def principal():
    import mir_eval, torch; from beat_this.model.postprocessor import Postprocessor
    datos = pickle.load(open(CACHE, "rb")) if CACHE.exists() else activaciones()
    for limpio in (False, True):
        piano, guit = [], []
        for g, f, dur, b, d, ref in datos:
            p, q = Postprocessor("minimal")(torch.tensor(b), torch.tensor(d))
            if limpio and len(p): p, q = midi.limpiar_pulsos(p, q, b[np.round(p * 50).astype(int).clip(0, len(b) - 1)])
            r = midi.Rejilla(p, q, duracion=dur)
            if g == "piano":
                e = mir_eval.beat.evaluate(np.asarray(ref), p); piano.append((e["F-measure"], e["Correct Metric Level Total"], e["Any Metric Level Total"], abs(np.log2(np.median(np.diff(ref)) / np.median(np.diff(p)))) < .1, r.bpm))
            else: guit.append((min(abs(r.bpm * z / ref - 1) for z in (.5, 1, 2)) < .03, abs(r.bpm / ref - 1) < .03, r.origen == "detectado", r.origen == "detectado" and min(abs(r.bpm * z / ref - 1) for z in (.5, 1, 2)) >= .03))
        P, G = np.array(piano), np.array(guit, float)
        print("con limpieza" if limpio else "sin limpieza", f"| piano ({len(P)}): F {P[:,0].mean():.3f}  continuidad {P[:,1].mean():.3f}  a cualquier nivel {P[:,2].mean():.3f}  tempo bien {P[:,3].mean():.2f}  BPM más alto {P[:,4].max():.0f}"
              f" | guitarra ({len(G)}): tempo bien {G[:,0].mean():.3f}  exacto {G[:,1].mean():.3f}  pulso claro {G[:,2].mean():.3f}  claro y equivocado {int(G[:,3].sum())}")


if __name__ == "__main__": principal()
