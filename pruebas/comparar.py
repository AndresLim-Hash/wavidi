"""MuScriptor contra los especialistas en los mismos audios (fragmentos de 30 s, el modelo se carga una vez)."""
import sys, types, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parents[1] / "motor"))
src = (Path(__file__).parent / "medir.py").read_text(encoding="utf-8").replace("\nmain()\n", "\n")
M = types.ModuleType("m"); M.__file__ = str(Path(__file__).parent / "medir.py"); exec(compile(src, M.__file__, "exec"), M.__dict__)
import numpy as np, torch
from muscriptor import NoteEndEvent, TranscriptionModel
mod = TranscriptionModel.load_model(M.m.ruta_muscriptor(), device="cuda")
GR = {"piano": ["acoustic_piano"], "guitarra": ["acoustic_guitar"], "voz": ["voice"], "bateria": ["drums"]}
for que in sys.argv[1:]:
    fa, fb = [], []
    for nom, x, ref in getattr(M, "casos_" + que)(5):
        x = x[:, :44100 * 30]; t = time.time()
        with torch.inference_mode():
            est = [(e.start_event.start_time, e.end_time, e.start_event.pitch) for e in
                   mod.transcribe((torch.from_numpy(M.base.a_mono(x, 44100, 16000))[None], 16000), instruments=GR[que]) if isinstance(e, NoteEndEvent)]
        t = time.time() - t
        if que == "bateria": est = [(a, b, M.CLASE[p]) for a, b, p in est if p in M.CLASE]
        esp = M.plano({"piano": M.m.piano, "bateria": M.m.bateria, "voz": lambda x, s: M.m.voz(x, s, curva=False), "guitarra": lambda x, s: M.m.alta_resolucion(x, s, "guitarra")}[que](x, 44100))
        refs = ref if que == "voz" else [ref]; refs = [[n for n in r if n[0] < 30] for r in refs]
        for e, f in ((est, fa), (esp, fb)): f.append([np.mean([M.puntuar(r, e)[k] for r in refs]) for k in ("P", "R", "F", "Fc", "sesgo")])
        print(que, nom[:24], "MuScriptor", np.round(fa[-1], 3), "especialista", np.round(fb[-1], 3), f"{t:.0f}s", flush=True)
    print("MEDIA", que, "MuScriptor P/R/F/Fc/sesgo", np.mean(fa, 0).round(3), "| especialista", np.mean(fb, 0).round(3), flush=True)
