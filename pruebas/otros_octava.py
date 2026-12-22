"""¿Suena cada pista de BabySlakh en la octava en que está escrita? Energía del espectro real por desplazamiento."""
import sys
from pathlib import Path
import numpy as np, yaml, pretty_midi, librosa
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor"))
import soundfile as sf
FAM = ("Bass", "Drums", "Guitar", "Piano")
for d in sorted((R / "datos/babyslakh_16k").iterdir())[:10]:
    for k, i in yaml.safe_load((d / "metadata.yaml").read_text())["stems"].items():
        w, md = d / f"stems/{k}.wav", d / f"MIDI/{k}.mid"
        if i["inst_class"] in FAM or not w.exists() or not md.exists(): continue
        x, sr = sf.read(w, dtype="float32", start=16000 * 40, stop=16000 * 70)
        ns = [n for q in pretty_midi.PrettyMIDI(str(md)).instruments for n in q.notes if 40 <= n.start < 69 and n.end - n.start > .15]
        if len(ns) < 8 or abs(x).max() < 1e-4: continue
        C = np.abs(librosa.cqt(x, sr=sr, hop_length=256, fmin=librosa.midi_to_hz(12), n_bins=96)) ; r = {}
        # desplazamiento cuya fundamental tiene energía Y la octava inferior no: se mira cuál es el pico más grave
        sh = []
        for n in ns:
            a, b = int((n.start - 40 + .05) * sr / 256), int((min(n.end, 70) - 40) * sr / 256)
            c = C[:, a:max(b, a + 1)].mean(1); e = {s: c[n.pitch - 12 + s] if 0 <= n.pitch - 12 + s < 96 else 0 for s in (-24, -12, 0, 12, 24)}
            g = max(e.values()); sh.append(next(s for s in (-24, -12, 0, 12, 24) if e[s] > .25 * g))
        v, c = np.unique(sh, return_counts=True)
        print(d.name[-2:], k, f"{i['midi_program_name'][:22]:22} {i['plugin_name'][:28]:28} n={len(ns)}", dict(zip(v.tolist(), (c / len(sh)).round(2).tolist())))
