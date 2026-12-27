"""Mide la precisión contra grabaciones con referencia (mir_eval, las reglas estándar del campo).

    python medir.py piano|guitarra|voz|bateria|mezcla [n]

Ataque: mismo tono y +-50 ms. Completa: además el final con +-50 ms o el 20 % de la duración.
"""
import json, sys, time
from pathlib import Path
import numpy as np
import mir_eval, pretty_midi
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
sys.stdout.reconfigure(encoding="utf-8")
from atm import base, modelos as m
VC = R.parent / "VocalChief/data"
SR = 44100


def matriz(notas):
    notas = [(a, max(b, a + 0.01), p) for a, b, p in notas]
    if not notas: return np.zeros((0, 2)), np.zeros(0)
    x = np.array(notas, float)
    return x[:, :2], 440 * 2 ** ((x[:, 2] - 69) / 12)


def puntuar(ref, est, tol=0.05):
    ri, rp = matriz(ref); ei, ep = matriz(est)
    if not len(ei): return dict(P=0, R=0, F=0, Fc=0, sesgo=0, mad=0)
    P, Rr, F, _ = mir_eval.transcription.precision_recall_f1_overlap(ri, rp, ei, ep, onset_tolerance=tol, offset_ratio=None)
    Fc = mir_eval.transcription.precision_recall_f1_overlap(ri, rp, ei, ep, onset_tolerance=tol)[2]
    par = mir_eval.transcription.match_notes(ri, rp, ei, ep, onset_tolerance=0.05, offset_ratio=None)
    d = np.array([ei[j, 0] - ri[i, 0] for i, j in par]) * 1000 if par else np.zeros(1)
    return dict(P=P, R=Rr, F=F, Fc=Fc, sesgo=float(np.median(d)), mad=float(np.median(np.abs(d - np.median(d)))))


def plano(p): return [(n.inicio, n.fin, n.exacto or n.tono) for n in p.notas]


def de_midi(ruta, hasta=1e9, bateria=False):
    pm = pretty_midi.PrettyMIDI(str(ruta))
    return [(n.start, n.end, n.pitch) for i in pm.instruments if bateria or not i.is_drum for n in i.notes if n.start < hasta]


def casos_piano(n):
    for w in sorted((R / "datos/maestro").glob("*.wav"))[:n]:
        yield w.stem[-30:], base.cargar_audio(w)[:, :SR * 90], de_midi(w.with_suffix(".midi"), 90)


def casos_guitarra(n):
    fs = sorted((VC / "guitarset/raw_ann").glob("*.jams"))
    for f in fs[7 :: max(1, len(fs) // n - 7)][:n]:
        ref = [(o["time"], o["time"] + o["duration"], round(o["value"])) for a in json.loads(f.read_text())["annotations"]
               if a["namespace"] == "note_midi" for o in a["data"]]
        yield f.stem, base.cargar_audio(VC / "guitarset/audio_mono-mic" / (f.stem + "_mic.wav")), ref


def casos_voz(n):
    fs = sorted((VC / "vocadito/Audio").glob("*.wav"))
    for f in fs[:: max(1, len(fs) // n)][:n]:
        refs = []
        for an in ("A1", "A2"):
            x = np.loadtxt(VC / f"vocadito/Annotations/Notes/{f.stem}_notes{an}.csv", delimiter=",", ndmin=2)
            refs.append([(a, a + d, 69 + 12 * np.log2(h / 440)) for a, h, d in x])
        yield f.stem, base.cargar_audio(f), refs


CLASE = {35: 36, 36: 36, 37: 38, 38: 38, 39: 38, 40: 38, 41: 47, 43: 47, 45: 47, 47: 47, 48: 47, 50: 47, 42: 42, 44: 42, 46: 42,
         49: 49, 51: 49, 52: 49, 53: 49, 55: 49, 57: 49, 59: 49}


# Las anotaciones de esta pieza van 1,736 s tarde respecto a su audio (comprobado solo con el audio: docs/wavidi_reconocimiento.md).
CORRIDAS = {"MusicDelta_Disco": 1.736}


def casos_bateria(n):
    import csv
    raiz = R / "vendor/MDBDrumsPlusPlus"
    fs = list(csv.DictReader(open(raiz / "metadata.csv", encoding="utf-8")))
    for f in fs[:: max(1, len(fs) // n)][:n]:
        d = next((v for k, v in CORRIDAS.items() if k in f["audio_path"]), 0.0)
        ref = [(a - d, b - d, CLASE[p]) for a, b, p in de_midi(raiz / f["midi_path"], bateria=True) if p in CLASE and a >= d]
        yield f["style"], base.cargar_audio(raiz / f["audio_path"]), ref


def mezcla(n):
    """Separación + especialistas en canciones de BabySlakh (45 s), por familia de instrumento."""
    import yaml
    suma = {}
    fam = {"vocals": None, "bass": "Bass", "drums": "Drums", "guitar": "Guitar", "piano": "Piano"}
    for d in sorted((R / "datos/babyslakh_16k").iterdir())[:n]:
        x = base.cargar_audio(d / "mix.wav")[:, SR * 20:SR * 65]
        st = m.separar(x)
        meta = yaml.safe_load((d / "metadata.yaml").read_text())["stems"]
        for k, f in fam.items():
            if f is None: continue
            ref = [q for s, i in meta.items() if i["inst_class"] == f and (d / f"MIDI/{s}.mid").exists() for q in de_midi(d / f"MIDI/{s}.mid", 65, f == "Drums")]
            # El bajo de BabySlakh está escrito una octava por encima de lo que suena (medido en el audio).
            ref = [(a - 20, b - 20, CLASE.get(p, 0) if f == "Drums" else p - 12 * (f == "Bass")) for a, b, p in ref if a >= 20]
            if len(ref) < 10: continue
            est = {"bass": lambda y: m.alta_resolucion(y, SR, "bajo"), "guitar": lambda y: m.alta_resolucion(y, SR, "guitarra"),
                   "piano": lambda y: m.piano(y, SR), "drums": lambda y: m.bateria(y, SR)}[k](st[k])
            e = plano(est)
            if f == "Drums": e = [(a, b, CLASE.get(p, 0)) for a, b, p in e]
            r = puntuar(ref, e); suma.setdefault(f, []).append(r)
            print(f"{d.name} {f:8}", " ".join(f"{a}={b:.3f}" for a, b in r.items()), "notas", len(ref), len(est.notas), flush=True)
    for f, v in suma.items(): print("MEDIA", f, " ".join(f"{k}={np.mean([q[k] for q in v]):.3f}" for k in v[0]))


def main():
    if sys.argv[1] == "mezcla": return mezcla(int(sys.argv[2]))
    que, n = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 6
    filas = []
    for nombre, x, ref in globals()["casos_" + que](n):
        t = time.time()
        if que == "voz":
            est = plano(m.voz(x, SR, curva=False))
            # Con dos anotadores se da la media; `entre` es cuánto coinciden ellos entre sí (el techo realista).
            a, b = puntuar(ref[0], est), puntuar(ref[1], est)
            r = {k: (a[k] + b[k]) / 2 for k in a}; r["entre"] = puntuar(ref[0], ref[1])["F"]
        else:
            est = plano({"piano": m.piano, "bateria": m.bateria}[que](x, SR) if que != "guitarra" else m.alta_resolucion(x, SR, "guitarra"))
            if que == "bateria": est = [(a, b, CLASE.get(p, 0)) for a, b, p in est]  # por familias, como la referencia
            r = puntuar(ref, est)
        r["s"] = time.time() - t
        filas.append(r)
        print(f"{nombre[:32]:32}", " ".join(f"{k}={v:.3f}" if k not in ("sesgo", "mad", "s") else f"{k}={v:.1f}" for k, v in r.items()), flush=True)
    print(f"{'MEDIA ' + que:32}", " ".join(f"{k}={np.mean([f[k] for f in filas]):.3f}" for k in filas[0]))


if __name__ == "__main__": main()
