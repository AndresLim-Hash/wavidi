"""Impone vibratos y deslizamientos conocidos a notas reales sostenidas (leyéndolas a velocidad variable) y mira qué entiende WAVIDI.

    python medir_gestos.py voz|saxo|bajo carpeta
"""
import json, re, subprocess, sys
from pathlib import Path

import numpy as np

R = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(R / "motor"), str(R / "pruebas")]
import convertir  # noqa: E402
sys.stdout = convertir._protocolo
SR, LARGO = 44100, 1.1
suave = lambda t, a, b: 0.5 - 0.5 * np.cos(np.pi * np.clip((t - a) / (b - a), 0, 1))
CASOS = {  # nombre: (semitonos según el tiempo, gesto esperado)
    "quieta": (lambda t: 0 * t, None),
    "vibrato 5,5 Hz ±50": (lambda t: 0.5 * np.sin(2 * np.pi * 5.5 * (t - 0.25)) * (t > 0.25), ("vibrato", 5.5, 0.5)),
    "vibrato 6,5 Hz ±30": (lambda t: 0.3 * np.sin(2 * np.pi * 6.5 * (t - 0.25)) * (t > 0.25), ("vibrato", 6.5, 0.3)),
    "sube 2 en 0,4 s": (lambda t: 2 * suave(t, 0.35, 0.75), ("mueve", 2, 0.4)),
    "baja 5 en 0,5 s": (lambda t: -5 * suave(t, 0.3, 0.8), ("mueve", -5, 0.5)),
    "entra desde -1,5": (lambda t: -1.5 * (1 - suave(t, 0.03, 0.17)), ("mueve", 1.5, 0.14)),
    "cae 3 al final": (lambda t: -3 * suave(t, LARGO - 0.3, LARGO), ("mueve", -3, 0.3)),
}


def bases(que, n=4):
    """Trozos largos y estables de notas de verdad."""
    import soundfile as sf
    from atm import afinacion as af, base
    if que == "saxo":
        fs = [f for f in sorted((R / "datos/bach10/Bach10-mf0-synth/audio_stems").glob("*saxphone*.wav")) if not f.name.startswith("._")]
    elif que == "bajo":
        fs = []
        for d in sorted((R / "datos/babyslakh_16k").glob("Track*")):
            y = (d / "metadata.yaml").read_text(encoding="utf8")
            fs += [d / "stems" / f"{m[0]}.wav" for m in re.findall(r"^  (S\d+):\n(?:    .*\n)*?    inst_class: (Bass)", y, re.M) if (d / "stems" / f"{m[0]}.wav").exists()]
    else:
        fs = sorted((R / "datos/afinacion/vocalset/straight").glob("*.wav"))
    dev, sal = base.dispositivo(), []
    for f in fs:
        if len(sal) >= n: break
        x = base.cargar_audio(f)[:, :SR * 20].mean(0)
        nota, per = af.seguir(base.a_mono(x, SR, 16000), dev, 32.0 if que == "bajo" else 60.0)
        k, w = 0, int(1.3 / af.PASO)
        while k + w < len(nota):
            y = x[int(k * af.PASO * SR):int((k + w) * af.PASO * SR)]
            env = np.sqrt(np.convolve(y ** 2, np.ones(2048) / 2048, "same"))[2048:-2048:512]
            if per[k:k + w].min() > 0.6 and np.ptp(nota[k:k + w]) < 0.5 and env.min() > (0.08 if que == "bajo" else 0.25) * env.max() and env.max() > 0.01:
                sal.append((y / np.abs(y).max() * 0.5, float(np.median(nota[k:k + w])))); break
            k += 10
    return sal


def leer(y, st):
    """`y` con la afinación movida `st` semitonos en cada instante."""
    p = np.minimum(np.cumsum(2 ** (st / 12)), len(y) - 2)
    i = p.astype(int)
    z = y[i] * (1 - (p - i)) + y[i + 1] * (p - i)
    t = np.arange(len(z)) / SR
    return z * np.clip(t / 0.012, 0, 1) * np.clip((t[-1] - t) / 0.03, 0, 1)


def main():
    from atm import modelos as m
    que, carpeta = sys.argv[1], Path(sys.argv[2]); carpeta.mkdir(parents=True, exist_ok=True)
    trozos, lista, x, t0 = bases(que), [], [np.zeros(SR // 2)], 0.5
    t = np.arange(int(LARGO * SR)) / SR
    for y, tono in trozos:
        for nombre, (f, gesto) in CASOS.items():
            lista.append((t0, tono, nombre, gesto)); x += [leer(y, f(t)), np.zeros(int(0.6 * SR))]; t0 += len(t) / SR + int(0.6 * SR) / SR
    x = np.concatenate(x).astype(np.float32); a = np.stack([x, x])
    import soundfile as sf
    sf.write(carpeta / f"{que}.wav", a.T, SR)
    p = m.voz(a, SR) if que == "voz" else m.alta_resolucion(a, SR, que)
    js = carpeta / f"{que}.json"
    js.write_text(json.dumps({"duracion": len(x) / SR, "bpm": 120, "compas": 4, "tempo_detectado": False, "fiel": "", "cuantizado": "", "pistas": [
        {"nombre": que, "bateria": False, "programa": 0, "notas": [[n.inicio, n.fin, n.tono, n.vel] for n in p.notas], "curvas": {str(i): n.curva for i, n in enumerate(p.notas) if n.curva}}]}), encoding="utf8")
    subprocess.run([str(R / "build/AtmTests_artefacts/Release/AtmTests.exe"), "afinacion", "analizar", str(js), str(js.with_suffix(".gestos.json"))], check=True, stdout=subprocess.DEVNULL)
    g = json.loads(js.with_suffix(".gestos.json").read_text(encoding="utf8"))[0]["gestos"]
    print(f"\n{que}: {len(trozos)} notas base de {[round(b, 1) for _, b in trozos]}")
    bien = {}
    for t0, tono, nombre, gesto in lista:
        ns = [n for n in p.notas if t0 - 0.15 < (n.inicio + n.fin) / 2 < t0 + LARGO + 0.15]
        gs = [q for q in g if t0 - 0.05 < (q[2] + q[3]) / 2 < t0 + LARGO + 0.05]
        vib = [q for q in gs if q[0] == 0]; mov = [q for q in gs if q[0] > 0]
        if gesto is None: ok = not gs
        elif gesto[0] == "vibrato": ok = any(abs(q[5] / gesto[1] - 1) < 0.06 and abs(q[4] / gesto[2] - 1) < 0.3 for q in vib)
        else: ok = not vib and abs(sum(q[4] for q in mov) - gesto[1]) < 0.15 * abs(gesto[1]) + 0.15
        b = bien.setdefault(nombre, [0, 0, []]); b[0] += ok; b[1] += 1; b[2].append(len(ns))
        if not ok or "-v" in sys.argv: print("   ", "bien" if ok else "MAL ", nombre, f"base {tono:.1f}", "notas", [(round(n.inicio - t0, 2), round(n.fin - t0, 2), n.tono, "c" if n.curva else "-") for n in ns], "gestos", [("vib ent sal des enl".split()[q[0]], round(q[2] - t0, 2), round(q[3] - t0, 2), round(q[4], 2), round(q[5], 1)) for q in gs])
    for n, (b, c, k) in bien.items(): print(f"  {n:20s} {b} de {c} · notas por caso {k}")


if __name__ == "__main__":
    main()
