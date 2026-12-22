"""Salida cruda de Basic Pitch con umbrales variables + fusiones con YourMT3+."""
import sys, json, os
from pathlib import Path
sys.path.append(str(Path(__file__).parents[1] / "motor/libs_yourmt3"))
import numpy as np, soundfile as sf, tempfile, scipy.signal, contextlib, io
if not hasattr(scipy.signal, "gaussian"): scipy.signal.gaussian = scipy.signal.windows.gaussian
from basic_pitch.inference import run_inference, Model
from basic_pitch.note_creation import model_output_to_notes
import basic_pitch, mir_eval
T = mir_eval.transcription
mod = Model(Path(basic_pitch.__file__).parent / "saved_models/icassp_2022/nmp.onnx"); D = Path(sys.argv[1])
ref = json.load(open(D / "refo.json")); ks = sorted(ref)
Y = {m: {k: [n for n in v if not n[4]] for k, v in json.load(open(D / f"{m}.json")).items()} for m in ("nops", "ps")}
crudo = {}
for k in ks:
    with tempfile.TemporaryDirectory() as t:
        w = Path(t) / "a.wav"; sf.write(w, np.load(D / f"{k}.npy"), 16000); crudo[k] = run_inference(w, mod)
def bp(k, on, fr):
    return [[float(a), float(b), int(p), 0, False] for a, b, p, *_ in model_output_to_notes(crudo[k], on, fr, min_note_len=11, include_pitch_bends=False)[1]]
import librosa
MIT = ks[::2]; OTRA = ks[1::2]
CQ = {k: np.abs(librosa.cqt(np.load(D / f"{k}.npy"), sr=16000, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=90)) for k in ks}
def en(k, n, p):
    a, b = int((n[0] + .03) * 62.5), int(min(n[1], n[0] + 1) * 62.5); c = CQ[k][:, a:max(b, a + 1)]
    return c[p - 12].mean() if c.size and 0 <= p - 12 < 90 else 0
def suena(l, n, p, tol=.1): return any(m[2] == p and (abs(m[0] - n[0]) < tol or min(m[1], n[1]) - max(m[0], n[0]) > .5 * (n[1] - n[0])) for m in l)
def oct_bp(a, b):
    r = []
    for n in a:
        p = n[2]
        if not suena(b, n, p): p = next((q for q in (p - 12, p + 12, p - 24) if suena(b, n, q)), p)
        if not suena(r, n, p, .05): r.append([n[0], n[1], p, *n[3:]])
    return r
def oct_cq(k, a, u):
    r = []
    for n in a:
        p = n[2]
        if en(k, n, p - 12) > u * en(k, n, p) and not suena(a, n, p - 12): p -= 12
        if not suena(r, n, p, .05): r.append([n[0], n[1], p, *n[3:]])
    return r
def apoyo(a, b):  # de Basic Pitch solo entra lo que no es un armónico de algo que ya suena
    return [n for n in b if not any(suena(a, n, n[2] - h) for h in (12, 19, 24))]
def union(a, b, tol=.1):
    """Añade a `a` las notas de `b` que no suenan ya (mismo tono solapado o ataque cercano)."""
    r = list(a)
    for n in b:
        if not any(m[2] == n[2] and (abs(m[0] - n[0]) < tol or min(m[1], n[1]) - max(m[0], n[0]) > .5 * (n[1] - n[0])) for m in a): r.append(n)
    return r
def mat(n): x = np.array([(a, max(b, a + .01), p) for a, b, p, *_ in n], float); return x[:, :2], 440 * 2 ** ((x[:, 2] - 69) / 12)
def nota(nom, f, ks=None):
    ks = ks or MIT
    s = {}
    for k in ks:
        e = f(k); v = [T.precision_recall_f1_overlap(*mat(ref[k]), *mat(e), offset_ratio=None, onset_tolerance=t) for t in (.05, .1)] if e else [(0, 0, 0)] * 2
        q = lambda z: [(a, b, p % 12 + 60) for a, b, p, *_ in z]
        s.setdefault(k[:4], []).append([*v[0][:3], v[1][2], T.precision_recall_f1_overlap(*mat(q(ref[k])), *mat(q(e)), offset_ratio=None, onset_tolerance=.1)[2] if e else 0])
    print(f"{nom:26}", " | ".join(f"{g} P{a:.2f} R{b:.2f} F50 {c:.3f} F100 {d:.3f} sin8va {z:.3f}" for g, v in s.items() for a, b, c, d, z in [np.mean(v, 0)]), flush=True)

B = {(o, f): {k: bp(k, o, f) for k in ks} for o, f in ((.5, .3), (.6, .4), (.7, .5))}
F = {"nops": lambda k: Y["nops"][k], "bp.6": lambda k: B[.6, .4][k]}
for o, f in B:
    b = B[o, f]
    F[f"y>bp {o}"] = lambda k, b=b: oct_bp(Y["nops"][k], b)
    F[f"y>bp {o} + bp"] = lambda k, b=b: union(oct_bp(Y["nops"][k], b), b[k] if False else b)
    F[f"y>bp {o} + bp sin arm"] = lambda k, b=b: b
for o, f in B:
    F[f"y>bp {o}"] = lambda k, o=o, f=f: oct_bp(Y["nops"][k], B[o, f][k])
    F[f"y>bp {o} + bp"] = lambda k, o=o, f=f: union(oct_bp(Y["nops"][k], B[o, f][k]), B[o, f][k])
    F[f"y>bp {o} + bp sin arm"] = lambda k, o=o, f=f: (lambda a: union(a, apoyo(a, B[o, f][k])))(oct_bp(Y["nops"][k], B[o, f][k]))
for u in (.25, .5, 1.):
    F[f"y>cq {u}"] = lambda k, u=u: oct_cq(k, Y["nops"][k], u)
    F[f"y>cq {u} + bp.6"] = lambda k, u=u: union(oct_cq(k, Y["nops"][k], u), B[.6, .4][k])
    F[f"y>cq {u} + bp.6 sin arm"] = lambda k, u=u: (lambda a: union(a, apoyo(a, B[.6, .4][k])))(oct_cq(k, Y["nops"][k], u))
for nom, f in F.items(): nota(nom, f)
print("--- otra mitad")
for nom, f in F.items(): nota(nom, f, OTRA)
