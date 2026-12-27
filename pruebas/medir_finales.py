"""Mide las notas enteras (ataque, tono y final) antes y después de arreglar_notas y quitar_paso (motor/atm/afinacion.py).

    python medir_finales.py saxo|bajo|mezcla|voz [canciones]

Los modelos se pasan una vez y se guardan en datos/finales; para repetirlos, borra esa carpeta. saxo: Bach10. bajo y mezcla: BabySlakh,
el bajo suelto y separado de la canción. voz: vocadito, contra la media de sus dos anotadores.
"""
import copy, importlib.util, pickle, sys
from pathlib import Path

import mir_eval, numpy as np

R = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(R / "motor"), str(R / "pruebas")]
from atm import afinacion as af, base, modelos as m  # noqa: E402
SR = 44100
LIMITES = {"voz": (50.0, 1400.0), "saxo": (80.0, 1400.0)}


def casos(que):
    """(nombre, audio, [referencias]) con notas (inicio, fin, tono)."""
    if que == "voz":
        s = importlib.util.spec_from_loader("medir", loader=None); M = importlib.util.module_from_spec(s); M.__file__ = str(R / "pruebas/medir.py")
        exec(compile((R / "pruebas/medir.py").read_text(encoding="utf8").replace('\nif __name__ == "__main__": main()', "\n"), "medir", "exec"), M.__dict__)
        yield from M.casos_voz(40)
    elif que == "saxo":
        B = R / "datos/bach10/Bach10-mf0-synth"
        for w in sorted((B / "audio_stems").glob("[0-9]*saxphone*.wav")):
            a = np.loadtxt(B / "annotation_stems" / (w.stem + ".csv"), delimiter=","); t, f = a[:, 0], a[:, 1]; h = np.median(np.diff(t))
            q = np.where(f > 0, np.round(69 + 12 * np.log2(np.maximum(f, 1) / 440)), 0)
            c = np.r_[0, np.flatnonzero(np.diff(q)) + 1, len(q)]
            yield w.stem, base.cargar_audio(w)[:, :SR * 30], [[(float(t[i]), float(t[j - 1] + h), int(q[i])) for i, j in zip(c, c[1:]) if q[i] and (j - i) * h >= 0.1 and t[i] < 30]]
    else:
        import pretty_midi, yaml
        a, b = (20, 65) if que == "mezcla" else (40, 70)
        for d in sorted((R / "datos/babyslakh_16k").iterdir())[:10 if que == "mezcla" else 20]:
            bajos = [k for k, i in yaml.safe_load((d / "metadata.yaml").read_text())["stems"].items() if i["inst_class"] == "Bass" and (d / f"MIDI/{k}.mid").exists() and (d / f"stems/{k}.wav").exists()]
            notas = {k: [(n.start - a, min(n.end, b) - a, n.pitch) for q in pretty_midi.PrettyMIDI(str(d / f"MIDI/{k}.mid")).instruments for n in q.notes if a <= n.start < b] for k in bajos}
            if que == "mezcla":
                ref = [n for k in bajos for n in notas[k]]
                if len(ref) >= 10: yield d.name, m.separar(base.cargar_audio(d / "mix.wav")[:, SR * a:SR * b])["bass"], [ref]
                continue
            for k in bajos:
                x = base.cargar_audio(d / f"stems/{k}.wav")[:, SR * a:SR * b]
                if len(notas[k]) >= 8 and np.abs(x).max() > 1e-3: yield f"{d.name}_{k}", x, [notas[k]]


def preparar(que, nombre, x):
    """Las notas tal como salen del modelo, y la afinación."""
    guarda = af.arreglar_notas, m.arreglar_notas, dict(m._CURVA); m.arreglar_notas = lambda *a, **k: None; m._CURVA.clear()
    try:
        notas = (m.voz(x, SR, curva=False) if que == "voz" else m.alta_resolucion(x, SR, "saxo" if que == "saxo" else "bajo")).notas
    finally:
        m.arreglar_notas = guarda[1]; m._CURVA.update(guarda[2])
    mono = x.mean(0); nota, per = af.seguir(base.a_mono(x, SR, 16000), base.dispositivo(), *LIMITES.get(que, (32.0, 600.0)))
    return mono, notas, af.refinar(mono, SR, nota, per > 0.4), per


def puntuar(refs, notas):
    f = lambda z: (np.array([[a, max(b, a + 0.01)] for a, b, _ in z]).reshape(-1, 2), 440 * 2 ** ((np.array([c for *_, c in z], float) - 69) / 12))
    e = f([(n.inicio, n.fin, n.exacto if n.exacto is not None else n.tono) for n in notas])
    return np.mean([[mir_eval.transcription.precision_recall_f1_overlap(*f(r), *e, offset_ratio=o)[2] for o in (None, 0.2)] for r in refs], 0)


def main():
    que, n = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 99
    cache = R / "datos/finales" / que; cache.mkdir(parents=True, exist_ok=True); filas = []
    for k, (nombre, x, refs) in enumerate(casos(que)):
        if k >= n: break
        f = cache / f"{nombre}.pkl"
        if not f.exists(): f.write_bytes(pickle.dumps(preparar(que, nombre, x)))
        mono, antes, nota, per = pickle.loads(f.read_bytes())
        if que in ("bajo", "mezcla"):  # BabySlakh escribe el bajo una octava por encima de lo que suena
            refs = [max(([(a, b, c + o) for a, b, c in r] for o in (0, -12)), key=lambda r: puntuar([r], antes)[0]) for r in refs]
        despues = copy.deepcopy(antes); af.arreglar_notas(despues, mono, SR, 12.0 if que == "voz" else 9.0); af.quitar_paso(despues, nota, per)
        filas.append([*puntuar(refs, antes), *puntuar(refs, despues), len(antes), len(despues)])
        print(nombre[:36].ljust(36), "ataque %.3f -> %.3f" % (filas[-1][0], filas[-1][2]), "entera %.3f -> %.3f" % (filas[-1][1], filas[-1][3]), flush=True)
    z = np.array(filas)
    for t, a, b in (("ataque", 0, 2), ("entera", 1, 3)): print(f"{que} · {t}: {z[:, a].mean():.4f} -> {z[:, b].mean():.4f}, suben {(z[:, b] > z[:, a] + 1e-9).sum()} y bajan {(z[:, b] < z[:, a] - 1e-9).sum()} de {len(z)}")
    print("notas", int(z[:, 4].sum()), "->", int(z[:, 5].sum()))


if __name__ == "__main__":
    main()
