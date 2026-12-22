"""Mezcla completa -> separación -> `otros`, contra las notas de los demás instrumentos (30 s, octava que suena)."""
import sys, json
from pathlib import Path
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
import numpy as np, mir_eval
from atm import base, modelos as m
ref = json.load(open(Path(sys.argv[1]) / "refo.json")); T = mir_eval.transcription; v = []
M = lambda n: (np.array([(a, max(b, a + .01)) for a, b, _ in n]), np.array([440 * 2 ** ((p - 69) / 12) for *_, p in n]))
for k in sys.argv[2:]:
    x = base.cargar_audio(R / f"datos/babyslakh_16k/Track000{k}/mix.wav")[:, 44100 * 40:44100 * 70]
    ps = m.otros(m.separar(x)["other"], 44100); e = [(n.inicio, n.fin, n.tono) for p in ps for n in p.notas]; r = ref[f"slakh_{k}"]
    q = lambda z: [(a, b, p % 12 + 60) for a, b, p in z]
    f = [T.precision_recall_f1_overlap(*M(r), *M(e), offset_ratio=None, onset_tolerance=t) for t in (.05, .1)]; g = T.precision_recall_f1_overlap(*M(q(r)), *M(q(e)), offset_ratio=None)
    v.append((*f[0][:3], f[1][2], g[2])); print(k, np.round(v[-1], 2), len(r), len(e), [(p.nombre, len(p.notas)) for p in ps], flush=True)
print("MEDIA P R F50 F100 sin8va", np.mean(v, 0).round(3))
