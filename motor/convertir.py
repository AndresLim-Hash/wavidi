"""Convierte un audio en MIDI. Escribe el progreso en stdout como JSON, una línea por mensaje.

    python convertir.py cancion.mp3 --modo auto --salida carpeta
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
import time
import traceback
from pathlib import Path

# stdout queda reservado al protocolo: lo que impriman las librerías va a stderr.
# Dentro de un DAW no hay consola ni stderr válido, así que se usa un archivo de registro.
import tempfile
_protocolo = os.fdopen(os.dup(1), "w", encoding="utf-8", buffering=1)
REGISTRO = Path(tempfile.gettempdir()) / "AudioToMidi.log"
if sys.stderr is None or not sys.stderr.isatty():
    try:
        _f = open(REGISTRO, "w", encoding="utf-8", errors="replace", buffering=1)
    except OSError:  # otra conversión lo está usando
        _f = open(os.devnull, "w", encoding="utf-8")
    os.dup2(_f.fileno(), 2)
    sys.stderr = _f
os.dup2(2, 1)
sys.stdout = sys.stderr

MODOS = ("auto", "cancion", "voz", "piano", "guitarra", "bajo", "saxo", "bateria", "otro")


def emitir(tipo: str, **datos) -> None:
    _protocolo.write(json.dumps({"tipo": tipo, **datos}, ensure_ascii=False) + "\n")
    _protocolo.flush()


def transcribir(audio, sr: int, modo: str, idioma: str | None, avisar):
    """Devuelve (modo aplicado, pistas)."""
    import numpy as np
    from atm import modelos as m

    def tramo(a: float, b: float, texto: str):
        avisar(a, texto)
        return lambda x: avisar(a + (b - a) * x, texto)

    def solo(que: str, x, a: float, b: float):
        if que == "voz":
            return [m.voz(x, sr, idioma, progreso=tramo(a, b, "Transcribiendo la voz"))]
        if que == "piano":
            return [m.piano(x, sr, tramo(a, b, "Transcribiendo el piano"))]
        if que in ("guitarra", "bajo", "saxo"):
            return [m.alta_resolucion(x, sr, que, tramo(a, b, "Transcribiendo: " + que))]
        if que == "bateria":
            return [m.bateria(x, sr, tramo(a, b, "Transcribiendo la batería"))]
        return m.otros(x, sr, tramo(a, b, "Transcribiendo sintes, cuerdas y vientos"))

    if modo not in ("auto", "cancion"):
        return modo, solo(modo, audio, 0.05, 0.9)

    stems = m.separar(audio, 2, tramo(0.05, 0.35, "Separando los instrumentos"))
    energia = {k: float(np.mean(v ** 2)) for k, v in stems.items()}
    total = sum(energia.values()) + 1e-12
    destino = {"vocals": "voz", "piano": "piano", "guitar": "guitarra", "bass": "bajo", "drums": "bateria",
               "other": "otro"}
    if modo == "auto":
        mayor = max(energia, key=energia.get)
        if energia[mayor] / total > 0.93:
            que = destino[mayor]
            if que != "otro" or m.hay_otros():
                return que, solo(que, audio, 0.4, 0.9)  # un solo instrumento: se usa el audio original

    activos = [k for k in ("vocals", "guitar", "piano", "other", "bass", "drums")
               if energia[k] / total > 10 ** (-3.0)]
    if "other" in activos and not m.hay_otros():
        activos.remove("other")
        emitir("aviso", texto="Falta el modelo de sintes, cuerdas y vientos: esa parte no se ha convertido.")
    pistas = []
    for i, k in enumerate(activos):
        a, b = 0.35 + 0.5 * i / len(activos), 0.35 + 0.5 * (i + 1) / len(activos)
        pistas += solo(destino[k], stems[k], a, b)
    pistas, vistos = [p for p in pistas if p.notas], {}
    for p in pistas:  # «otros» puede traer otra guitarra u otro piano
        vistos[p.nombre] = vistos.get(p.nombre, 0) + 1
        if vistos[p.nombre] > 1:
            p.nombre += f" {vistos[p.nombre]}"
    return "cancion", pistas


def escribir_escucha(ruta: Path, audio, sr: int, pistas) -> None:
    """WAV de tres canales: original L/R y el MIDI sintetizado, para comparar de oído."""
    import numpy as np
    import soundfile as sf
    n = audio.shape[1]
    y = np.zeros(n + sr, np.float32)
    ruido = np.random.default_rng(0).standard_normal(sr // 4).astype(np.float32)
    for p in pistas:
        for q in p.notas:
            a = int(q.inicio * sr)
            if a >= n:
                continue
            g = (q.vel / 127) ** 1.5 * 0.2
            if p.bateria:
                largo = {36: 0.18, 38: 0.12, 47: 0.2, 42: 0.04}.get(q.tono, 0.25)
                t = np.arange(int(largo * sr)) / sr
                env = np.exp(-t * 5 / largo)
                if q.tono in (36, 47):
                    f = 55 if q.tono == 36 else 110
                    onda = np.sin(2 * np.pi * (f * t + 3 * (1 - np.exp(-t * 40)))) * 2
                else:
                    onda = ruido[:len(t)] * 0.6
            else:
                t = np.arange(int((min(q.fin - q.inicio, 12) + 0.04) * sr)) / sr
                f = 440 * 2 ** ((q.tono - 69) / 12)
                if q.curva:
                    c = np.interp(q.inicio + t, [x for x, _ in q.curva], [d for _, d in q.curva])
                    fase = 2 * np.pi * np.cumsum(f * 2 ** (c / 12)) / sr
                else:
                    fase = 2 * np.pi * f * t
                onda = sum(np.sin(h * fase) * 0.5 ** (h - 1) for h in (1, 2, 3, 4) if h * f < sr / 2.2)
                env = np.minimum(1, t / 0.004) * np.exp(-t * 1.2) * np.clip((t[-1] - t) / 0.04, 0, 1)
            z = min(len(t), len(y) - a)
            y[a:a + z] += (g * onda * env)[:z].astype(np.float32)
    y = y[:n]
    y *= 0.8 / max(0.8, float(np.abs(y).max()))
    sf.write(ruta, np.column_stack([audio[0], audio[1], y]), sr, subtype="PCM_16")


def convertir(entrada: Path, salida: Path, modo: str = "auto", idioma: str | None = None,
              bpm: float | None = None, avisar=lambda x, t: None, escucha: Path | None = None) -> dict:
    from atm import base, midi
    t0 = time.time()
    avisar(0.01, "Leyendo el audio")
    sr = 44100
    audio = base.cargar_audio(entrada, sr)
    dur = audio.shape[1] / sr
    if dur < 0.2:
        raise ValueError("El audio es demasiado corto.")
    if float(abs(audio).max()) < 1e-4:
        raise ValueError("El audio está en silencio.")
    aplicado, pistas = transcribir(audio, sr, modo, idioma, avisar)
    if not any(p.notas for p in pistas):
        raise ValueError("No se ha encontrado ninguna nota.")
    avisar(0.92, "Detectando el tempo")
    rej = midi.Rejilla(*midi.detectar_ritmo(audio, sr), bpm=bpm)
    avisar(0.97, "Escribiendo el MIDI")
    nombre = re.sub(r'[<>:"/\\|?*]', "_", entrada.stem)
    fiel, cuant = salida / f"{nombre} - fiel.mid", salida / f"{nombre} - cuantizado.mid"
    # La versión fiel se escribe al tempo del proyecto: al soltarla en el DAW coincide con el audio.
    midi.escribir(pistas, fiel, bpm or rej.bpm, rej.compas, en_pulsos=False)
    midi.escribir(midi.cuantizar(pistas, rej), cuant, rej.bpm, rej.compas, en_pulsos=True, bends=False)
    datos = {
        "modo": aplicado, "duracion": round(dur, 3), "bpm": round(rej.bpm, 3), "compas": rej.compas,
        "tempo_detectado": rej.detectada, "tempo_estable": rej.estable if rej.detectada else False,
        "fiel": str(fiel), "cuantizado": str(cuant), "segundos": round(time.time() - t0, 1),
        "pistas": [{"nombre": p.nombre, "bateria": p.bateria,
                    "notas": [[round(n.inicio, 4), round(n.fin, 4), n.tono, n.vel] for n in p.notas]} for p in pistas],
    }
    if escucha:
        escribir_escucha(escucha, audio, sr, pistas)
        datos["escucha"] = str(escucha)
    return datos


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("entrada", type=Path)
    ap.add_argument("--salida", type=Path, default=None, help="carpeta de destino (por defecto, la del audio)")
    ap.add_argument("--modo", choices=MODOS, default="auto")
    ap.add_argument("--idioma", choices=("en", "ja", "yue", "zh"), default=None)
    ap.add_argument("--bpm", type=float, default=None, help="tempo del proyecto")
    ap.add_argument("--escucha", type=Path, default=None, help="WAV con el original y el MIDI sintetizado")
    ap.add_argument("--json", type=Path, default=None, help="guarda aquí las notas y los datos del resultado")
    a = ap.parse_args()
    try:
        r = convertir(a.entrada, a.salida or a.entrada.parent, a.modo, a.idioma, a.bpm,
                      lambda x, t: emitir("progreso", valor=round(x, 3), texto=t), a.escucha)
        if a.json:
            a.json.parent.mkdir(parents=True, exist_ok=True)
            a.json.write_text(json.dumps(r, ensure_ascii=False), encoding="utf-8")
        notas = sum(len(p["notas"]) for p in r.pop("pistas"))
        emitir("resultado", notas=notas, **r)
        return 0
    except Exception as e:
        traceback.print_exc()
        texto = str(e) or type(e).__name__
        if "out of memory" in texto.lower():
            texto = "La GPU se ha quedado sin memoria. Cierra otros programas que la usen y vuelve a intentarlo."
        emitir("error", texto=texto)
        return 1


if __name__ == "__main__":
    sys.exit(main())
