import sys, types, collections
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parents[1] / "motor"))
src = (Path(__file__).parent / "medir.py").read_text(encoding="utf-8").replace('\nif __name__ == "__main__": main()', "\n")
M = types.ModuleType("m"); M.__file__ = str(Path(__file__).parent / "medir.py"); exec(compile(src, M.__file__, "exec"), M.__dict__)
import yaml, numpy as np, librosa
S = 44100
for t in ("Track00001", "Track00002", "Track00003"):
    d = M.R / "datos/babyslakh_16k" / t; meta = yaml.safe_load((d / "metadata.yaml").read_text())["stems"]
    for s, i in meta.items():
        if i["inst_class"] not in ("Bass", "Drums") or not (d / f"stems/{s}.wav").exists(): continue
        x = M.base.cargar_audio(d / f"stems/{s}.wav")[:, S*20:S*65]; dr = i["is_drum"]
        ref = [(a-20, b-20, M.CLASE.get(p, 0) if dr else p) for a, b, p in M.de_midi(d / f"MIDI/{s}.mid", 65, dr) if a >= 20]
        est = M.plano(M.m.bateria(x, S) if dr else M.m.alta_resolucion(x, S, "bajo"))
        print(t, i["inst_class"], i["plugin_name"], "stem limpio F", round(M.puntuar(ref, est)["F"], 3))
        if dr:
            print("  ref", collections.Counter(p for *_, p in ref), "est", collections.Counter(p for *_, p in est))
        else:
            for o in (-12, 12): print("  octava", o, round(M.puntuar(ref, [(a, b, p + o) for a, b, p in est])["F"], 3))
            # Altura física: f0 medida en el audio durante notas largas de la referencia.
            for a, b, p in [q for q in ref if q[1] - q[0] > .25][:3]:
                f = librosa.pyin(x[0][int(a*S):int(b*S)], fmin=25, fmax=400, sr=S, frame_length=4096)[0]
                print("   ref", p, "audio", np.round(librosa.hz_to_midi(np.nanmedian(f)), 2))
