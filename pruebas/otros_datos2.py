"""Añade el cuarteto Sibelius y la octava que suena en BabySlakh (refo.json)."""
import json, sys
from pathlib import Path
import numpy as np, yaml, pretty_midi, librosa, soundfile as sf
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
from atm import base
D = Path(sys.argv[1]); ref = json.load(open(D / "ref.json")); ref = {k: v for k, v in ref.items() if k[:4] != "sibe"}
for d in sorted((R / "datos/bach10sib/Bach10 Sibelius").iterdir()):
    ws = sorted(d.glob("*_gt_*.wav"))
    if not ws: continue
    xs = [base.a_mono(base.cargar_audio(w), 44100, 16000)[:480000] for w in ws]; n = min(map(len, xs)); x = sum(y[:n] for y in xs)
    np.save(D / f"sibe_{d.name[:2]}.npy", (x / abs(x).max() * .7).astype(np.float32))
    ref[f"sibe_{d.name[:2]}"] = [(q.start, q.end, q.pitch) for i in pretty_midi.PrettyMIDI(str(next(d.glob("*_gt.mid")))).instruments for q in i.notes if q.start < 30]
FAM = ("Bass", "Drums", "Guitar", "Piano"); refo = {k: v for k, v in ref.items() if k[:4] != "slak"}
for d in sorted((R / "datos/babyslakh_16k").iterdir())[:10]:
    out = []
    for k, i in yaml.safe_load((d / "metadata.yaml").read_text())["stems"].items():
        w, md = d / f"stems/{k}.wav", d / f"MIDI/{k}.mid"
        if i["inst_class"] in FAM or not w.exists() or not md.exists(): continue
        x, sr = sf.read(w, dtype="float32", start=640000, stop=1120000); ns = [n for q in pretty_midi.PrettyMIDI(str(md)).instruments for n in q.notes if 40 <= n.start < 70]
        if not ns or not len(x) or abs(x).max() < 1e-4: continue   # pista muda: no hay nada que transcribir
        C = np.abs(librosa.cqt(x, sr=sr, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=90)); sh = []
        for n in ns:
            a, b = int((n.start - 39.95) * sr / 256), int((min(n.end, 70) - 40) * sr / 256); c = C[:, a:max(b, a + 1)]
            if not c.size: continue
            c = c.mean(1); e = {s: c[n.pitch - 12 + s] if 0 <= n.pitch - 12 + s < 90 else 0 for s in (-24, -12, 0, 12, 24)}; sh.append(next(s for s in e if e[s] > .25 * max(e.values()) - 1e-12))
        v, c = np.unique(sh, return_counts=True); s = int(v[c.argmax()]); out += [(n.start - 40, n.end - 40, n.pitch + s) for n in ns]
        print(d.name[-2:], k, i["midi_program_name"], len(ns), "octava", s, round(c.max() / len(sh), 2))
    if f"slakh_{d.name[-2:]}" in ref and len(out) >= 10: refo[f"slakh_{d.name[-2:]}"] = out
json.dump(ref, open(D / "ref.json", "w")); json.dump(refo, open(D / "refo.json", "w")); print(sorted(refo))
