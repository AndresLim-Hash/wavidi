"""Mide la afinación continua contra audios de afinación conocida.

  bach     instrumentos reales resintetizados con su afinación exacta (Bach10-mf0-synth)
  voz      las curvas de voces reales de vocadito, cantadas por un sintetizador: así la afinación se conoce sin error
  vibrato  tonos con vibratos y deslizamientos calculados
"""
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

R = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(R / "motor"))
import convertir  # noqa: E402  (redirige stdout al registro)
sys.stdout = convertir._protocolo
VC = R.parent / "VocalChief/data"
SR = 44100


def cantar(tiempos, hz, sr=SR, fuerza=None, semilla=0, ruido=0.003):
    """Voz sintética: armónicos que siguen exactamente `hz` (0 = silencio), con formantes y un poco de aire."""
    n = int(tiempos[-1] * sr)
    t = np.arange(n) / sr
    hay = hz > 0
    f = np.interp(t, tiempos[hay], hz[hay])
    abre = np.interp(t, tiempos, hay.astype(float)) > 0.5
    env = np.convolve(abre.astype(float), np.hanning(441) / np.hanning(441).sum(), "same")
    if fuerza is not None:
        env = env * np.interp(t, fuerza[0], fuerza[1])
    fase = 2 * np.pi * np.cumsum(f) / sr
    y = np.zeros(n)
    for h in range(1, 41):
        fh = f * h
        g = sum(a / (1 + ((fh - c) / b) ** 2) for a, c, b in ((1, 550, 120), (0.6, 1150, 160), (0.25, 2700, 300))) + 0.02
        y += g / h ** 0.6 * np.sin(h * fase + h) * np.clip((0.45 * sr - fh) / 1000, 0, 1)
    y = y * env
    y /= max(1e-9, np.abs(y).max()) / 0.5
    return (y + np.random.default_rng(semilla).standard_normal(n) * ruido * env).astype(np.float32), abre


def casos(cual, cuantos):
    if cual == "bach":
        fs = sorted(f for f in (R / "datos/bach10/Bach10-mf0-synth/audio_stems").glob("*.wav") if not f.name.startswith("._"))
        paso = max(1, len(fs) // cuantos)
        for f in fs[::paso][:cuantos] if paso % 4 else fs[1::paso + 1][:cuantos]:
            x, sr = sf.read(f, dtype="float32")
            a = np.loadtxt(f.parents[1] / "annotation_stems" / (f.stem + ".csv"), delimiter=",")
            yield f.stem, x[: sr * 8], a[a[:, 0] < 8]
    if cual == "voz":
        for k in range(1, 41, max(1, 40 // cuantos)):
            x, sr = sf.read(VC / f"vocadito/Audio/vocadito_{k}.wav", dtype="float32", always_2d=True)
            x = x.mean(1)[: sr * 8]
            a = np.loadtxt(VC / f"vocadito/Annotations/F0/vocadito_{k}_f0.csv", delimiter=",")
            a = a[a[:, 0] < 8]
            m = len(x) // 441
            rms = np.sqrt((x[: m * 441].reshape(m, 441) ** 2).mean(1)) if sr == SR else np.ones(m)
            y, _ = cantar(a[:, 0], a[:, 1], fuerza=(np.arange(m) * 441 / sr, rms / rms.max()), semilla=k)
            yield f"vocadito_{k}", y, a
    if cual == "vibrato":
        t = np.arange(0, 8, 0.001)
        for k, (nota, vel, prof) in enumerate([(45, 5, 60), (52, 6, 40), (57, 5.5, 100), (60, 7, 80), (64, 6, 25), (69, 6.5, 150), (74, 5, 50), (40, 5.5, 40)][:cuantos]):
            c = nota + prof / 100 * np.sin(2 * np.pi * vel * t) * (t % 4 > 1) + 5 * np.clip((t - 4) / 0.12, 0, 1)
            hz = 440 * 2 ** ((c - 69) / 12)
            y, _ = cantar(t, hz, semilla=k)
            yield f"nota {nota}, {vel} Hz, ±{prof} cents", y, np.column_stack([t, hz])


def comparar(nota, fiable, paso, verdad):
    """Error en cents en los instantes de la verdad que están lejos de un silencio y que el medidor da por buenos."""
    t, hz = verdad[:, 0], verdad[:, 1]
    dt = t[1] - t[0]
    k = int(0.02 / dt)
    dentro = np.convolve(hz > 0, np.ones(2 * k + 1), "same") > 2 * k + 0.5
    ti = np.arange(len(nota)) * paso
    v = dentro & (np.interp(t, ti, fiable.astype(float)) > 0.99) & (t < ti[-1])
    e = 100 * (np.interp(t[v], ti, nota) - (69 + 12 * np.log2(hz[v] / 440)))
    return e, v.sum() / max(1, dentro.sum())


def main():
    from atm import afinacion as af, base, modelos
    dev = base.dispositivo()
    que = sys.argv[1:] or ["bach", "voz", "vibrato"]
    for cual in que:
        suma = {}
        for nombre, x, verdad in casos(cual, 8 if cual == "vibrato" else 10):
            g = R / "datos/afinacion/cache" / f"{cual}_{nombre.replace(' ', '_').replace(',', '')}.npz"
            if not g.exists():
                m16 = base.a_mono(x, SR, 16000)
                g.parent.mkdir(exist_ok=True)
                np.savez(g, *modelos._afinacion(m16, dev), *af.seguir(m16, dev))
            v, p, n1, p1 = np.load(g).values()
            res = {"antes (CREPE con ruido)": (v, p > 0.4, 0.01), "CREPE sin ruido": (n1, p1 > 0.4, af.PASO)}
            res["la de WAVIDI"] = (af.refinar(x, SR, n1, p1 > 0.4), p1 > 0.4, af.PASO)
            for k, (a, b, paso) in res.items():
                e, cob = comparar(a, b, paso, verdad)
                suma.setdefault(k, []).append((e, cob))
        print(f"\n{cual}: {len(next(iter(suma.values())))} audios")
        for k, l in suma.items():
            e = np.abs(np.concatenate([x for x, _ in l])); s = np.concatenate([x for x, _ in l])
            print(f"  {k:26s} mediana {np.median(e):5.2f}  p90 {np.percentile(e, 90):6.2f}  p99 {np.percentile(e, 99):7.1f} cents · a más de 50: {100 * (e > 50).mean():4.1f} % · sesgo {np.median(s):+.2f} · cubre {100 * np.mean([c for _, c in l]):.0f} %")


if __name__ == "__main__":
    main()
