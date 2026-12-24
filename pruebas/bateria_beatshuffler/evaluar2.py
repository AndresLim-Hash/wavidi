"""ADTOF frente a BeatShuffler y su fusión, por familia (bombo, caja, hat, tom, platos), +-50 ms.
La fusión y los umbrales se eligen en una mitad de las piezas y se miden en la otra (y al revés)."""
import sys, json, re, itertools
from pathlib import Path
sys.path.insert(0, r"H:\Proyectos de IA\AudioToMidi\motor")
import numpy as np, mir_eval, pretty_midi
from atm import base  # rutas de vendor
from adtof_pytorch import FRAME_RNN_THRESHOLDS, PeakPicker
T = Path(sys.argv[1]); FAM = ("bombo", "caja", "hat", "tom", "platos")
MDB = Path(r"H:\Proyectos de IA\AudioToMidi\vendor\MDBDrumsPlusPlus\annotations\midi")
XML = Path(r"H:\Proyectos de IA\_datos\BeatShuffler\BeatShufflerData_D\IDMT-SMT-Drums\datos\annotation_xml")
CL = {**{p: 0 for p in (35, 36)}, **{p: 1 for p in (37, 38, 39, 40)}, **{p: 2 for p in (42, 44, 46)},
      **{p: 3 for p in (41, 43, 45, 47, 48, 50)}, **{p: 4 for p in (49, 51, 52, 53, 55, 57, 59)}}
# Orden de DrumClass de BeatShuffler -> familia
BSF = {0: 0, 1: 1, 2: 1, 3: 1, 4: 3, 5: 2, 6: 2, 7: 4, 8: 4, 12: 2}
ADT = [0, 1, 3, 2, 4]  # columnas de ADTOF (35,38,47,42,49) -> familia

import csv
MAPA={Path(q["audio_path"]).stem: MDB.parents[1]/q["midi_path"] for q in csv.DictReader(open(MDB.parents[1]/"metadata.csv",encoding="utf8"))}
def ref(n):
    if n.startswith("Music"):
        return [(x.start, CL[x.pitch]) for i in pretty_midi.PrettyMIDI(str(MAPA[n])).instruments for x in i.notes if x.pitch in CL]
    s = (XML / (re.sub(r"_MIX$", "#MIX", n) + ".xml")).read_text(encoding="utf8")
    return [(float(a), {"KD": 0, "SD": 1, "HH": 2}[b]) for a, b in re.findall(r"<onsetSec>([\d.]+)</onsetSec>.*?<instrument>(\w+)<", s, re.S)]

def cuenta(r, e):
    c = np.zeros((5, 3), int)
    for f in range(5):
        a = np.array(sorted(t for t, k in r if k == f)); b = np.array(sorted(t for t, k in e if k == f))
        tp = len(mir_eval.util.match_events(a, b, 0.05)) if len(a) and len(b) else 0
        c[f] = tp, len(a), len(b)
    return c
F = lambda c: 2 * c[..., 0] / np.maximum(1, c[..., 1] + c[..., 2])

def picos(act, um):
    d = PeakPicker(thresholds=[float(x) for x in um], fps=100).pick(act.astype("float32"), labels=[0, 1, 2, 3, 4])[0]
    return [(t, f) for f, ts in d.items() for t in ts]

def picos_bs(act, um):
    sal = []
    for f in range(5):
        x = act[:, f]; y = np.pad(x, 3, constant_values=-1); mx = np.max([y[k:k + len(x)] for k in range(7)], 0); u = -9
        for i in np.where((x >= um[f]) & (x >= mx))[0]:
            if i - u > 3: sal.append((i / 100, f)); u = i
    return sal
P = {}
for j in sorted((T / "res").glob("*.json")):
    n = j.stem; d = json.loads(j.read_text(encoding="utf8"))
    b = np.fromfile(j.with_suffix(".act"), "<f4").reshape(-1, 5)
    a0 = np.load(T / "adt" / f"{n}.npy"); a = np.zeros_like(a0); a[:, ADT] = a0
    m = min(len(a), len(b)); P[n] = dict(r=ref(n), a=a[:m], b=b[:m], d=d)
um_a = np.zeros(5); um_a[ADT] = FRAME_RNN_THRESHOLDS
grupos = {"MDB acústica": [n for n in P if n.startswith("Music")], "IDMT acústica": [n for n in P if n.startswith("Real")],
          "IDMT sampleada": [n for n in P if n.startswith("Wave")], "IDMT electrónica": [n for n in P if n.startswith("Techno")]}
res = {}
def guarda(s, n, e): res.setdefault(s, {})[n] = cuenta(P[n]["r"], e)
for n, p in P.items():
    guarda("ADTOF (actual)", n, picos(p["a"], um_a))
    for m in ("off", "fast", "hq"):
        if m in p["d"]: guarda("BS plugin " + m, n, [(h[0], BSF[h[1]]) for h in p["d"][m] if h[1] in BSF])
    guarda("BS detector", n, picos_bs(p["b"], p["d"]["umbrales"]))

# Desfase del detector de BeatShuffler respecto a ADTOF: se mide con la referencia y se corrige en tramas.
def mezcla(p, w, s):
    b = np.roll(p["b"], s, 0); return w * p["a"] + (1 - w) * b
G = np.arange(.1, .95, .05); mitades = [[n for i, n in enumerate(sorted(P)) if i % 2 == k] for k in (0, 1)]
def afinar(ns, pesos):
    mejor = [(-1,)] * 5
    for w, s in itertools.product(pesos, (0, 1, 2) if pesos != (1,) else (0,)):
        x = {n: mezcla(P[n], w, s) for n in ns}
        for u in G:
            c = {n: cuenta(P[n]["r"], picos(x[n], [u] * 5)) for n in ns}
            for f in range(5):
                # media de los cuatro grupos, para que no mande el que más golpes tiene
                v = [F(sum(c[n][f] for n in ns if n in g)) for g in grupos.values() if sum(P_n[f] for P_n in (cuenta(P[n]["r"], [])[:, 1] for n in ns if n in g))]
                if np.mean(v) > mejor[f][0]: mejor[f] = (float(np.mean(v)), w, s, float(u))
    return mejor
if "--fusion" in sys.argv:
    for nombre, pesos in (("ADTOF reajustado", (1,)), ("BS detector reajustado", (0,)), ("FUSIÓN", (.3, .5, .7))):
        for k in (0, 1):
            q = afinar(mitades[k], pesos); print(nombre, "ajuste con mitad", k, [tuple(np.round(z, 2)) for z in q], flush=True)
            for n in mitades[1 - k]:
                e = []
                for f in range(5):
                    _, w, s, u = q[f]; e += [z for z in picos(mezcla(P[n], w, s), [u] * 5) if z[1] == f]
                guarda(nombre, n, e)
print("piezas", {g: len(v) for g, v in grupos.items()})
for g, ns in grupos.items():
    print("\n" + g, "golpes", dict(zip(FAM, sum(cuenta(P[n]["r"], [])[:, 1] for n in ns).tolist())))
    for s, d in res.items():
        c = sum(d[n] for n in ns); t = c.sum(0)
        print(f"  {s:24} F1 total {F(t):.3f}  P {t[0]/max(1,t[2]):.2f} R {t[0]/t[1]:.2f} | " + " ".join(f"{a} {F(c[i]):.2f}" for i, a in enumerate(FAM) if c[i][1]))
