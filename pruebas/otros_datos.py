"""Prepara fragmentos de 30 s de «otros instrumentos» con su referencia (sintes, cuerdas, vientos)."""
import json, sys
from pathlib import Path
import numpy as np, yaml
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
from atm import base
import pretty_midi
D = Path(sys.argv[1]); D.mkdir(parents=True, exist_ok=True)
ref = {}
B = R / "datos/bach10/Bach10-mf0-synth"
for w in sorted((B / "audio_mix").glob("[0-9]*.wav")):
    x = base.a_mono(base.cargar_audio(w), 44100, 16000)[:16000 * 30]
    notas = []
    for c in sorted((B / "annotation_stems").glob(w.name[:2] + "_*.csv")):
        a = np.loadtxt(c, delimiter=","); t, f = a[:, 0], a[:, 1]; h = np.median(np.diff(t))
        m = np.where(f > 0, np.round(69 + 12 * np.log2(np.maximum(f, 1) / 440)), 0); i = 0
        while i < len(m):
            j = i
            while j < len(m) and m[j] == m[i]: j += 1
            if m[i] and (j - i) * h >= 0.1 and t[i] < 30: notas.append((float(t[i]), float(t[j - 1] + h), int(m[i])))
            i = j
    np.save(D / f"bach_{w.name[:2]}.npy", x); ref[f"bach_{w.name[:2]}"] = notas
FAM = ("Bass", "Drums", "Guitar", "Piano")
for d in sorted((R / "datos/babyslakh_16k").iterdir())[:10]:
    st = yaml.safe_load((d / "metadata.yaml").read_text())["stems"]; mez, notas = 0, []
    for k, i in st.items():
        w, md = d / f"stems/{k}.wav", d / f"MIDI/{k}.mid"
        if i["inst_class"] in FAM or not w.exists() or not md.exists(): continue
        y = base.a_mono(base.cargar_audio(w), 44100, 16000)[16000 * 40:16000 * 70]; mez = mez + y
        notas += [(n.start - 40, n.end - 40, n.pitch) for q in pretty_midi.PrettyMIDI(str(md)).instruments for n in q.notes if 40 <= n.start < 70]
    if len(notas) >= 15: np.save(D / f"slakh_{d.name[-2:]}.npy", np.asarray(mez, np.float32)); ref[f"slakh_{d.name[-2:]}"] = notas
json.dump(ref, open(D / "ref.json", "w")); print({k: len(v) for k, v in ref.items()})
