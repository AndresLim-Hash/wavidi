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

from atm.errores import Explicado

# stdout queda reservado al protocolo: lo que impriman las librerías va a stderr.
# Dentro de un DAW no hay consola ni stderr válido, así que se usa un archivo de registro.
import tempfile
import threading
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


_uno_a_uno = threading.Lock()


def emitir(tipo: str, **datos) -> None:
    linea = json.dumps({"tipo": tipo, **datos}, ensure_ascii=False) + "\n"
    with _uno_a_uno:  # el reloj del avance escribe desde otro hilo
        _protocolo.write(linea)
        _protocolo.flush()


def atar_hijos() -> None:
    """Windows: si este proceso muere, también mueren los que haya lanzado (YourMT3+, FFmpeg...)."""
    if os.name != "nt":
        return
    import ctypes
    from ctypes import wintypes as w

    class Basico(ctypes.Structure):
        _fields_ = [("a", ctypes.c_int64), ("b", ctypes.c_int64), ("LimitFlags", w.DWORD), ("c", ctypes.c_size_t),
                    ("d", ctypes.c_size_t), ("e", w.DWORD), ("f", ctypes.c_size_t), ("g", w.DWORD), ("h", w.DWORD)]

    class Extendido(ctypes.Structure):
        _fields_ = [("basico", Basico), ("io", ctypes.c_uint64 * 6), ("m", ctypes.c_size_t * 4)]

    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateJobObjectW.restype = k.GetCurrentProcess.restype = w.HANDLE
    k.CreateJobObjectW.argtypes = [ctypes.c_void_p, w.LPCWSTR]
    k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]
    k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    grupo = k.CreateJobObjectW(None, None)
    info = Extendido()
    info.basico.LimitFlags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    # El identificador del grupo se deja abierto a propósito: Windows lo cierra al morir este proceso.
    if not (grupo and k.SetInformationJobObject(grupo, 9, ctypes.byref(info), ctypes.sizeof(info))
            and k.AssignProcessToJobObject(grupo, k.GetCurrentProcess())):
        print("No se pudo agrupar los procesos:", ctypes.get_last_error())


class Separadas:
    """Guarda en FLAC cada instrumento separado, para compararlo con su MIDI. Trabaja mientras se transcribe, así que no retrasa."""

    def __init__(self, carpeta: Path, volumen: float):
        from concurrent.futures import ThreadPoolExecutor
        self.carpeta, self.volumen = carpeta, volumen
        self._hilos, self._tareas = ThreadPoolExecutor(2), {}

    def _escribir(self, ruta: Path, x, sr: int) -> float:
        import numpy as np
        import soundfile as sf
        # Un instrumento solo puede pasar del máximo aunque la mezcla no lo haga: se guarda más bajo y se apunta cuánto.
        g = max(1.0, float(np.abs(x).max()) * self.volumen / 0.999)
        ruta.parent.mkdir(parents=True, exist_ok=True)
        sf.write(ruta, x.T * (self.volumen / g), sr, subtype="PCM_16")
        return g

    def guardar(self, que: str, x, sr: int) -> None:
        self._tareas[que] = self._hilos.submit(self._escribir, self.carpeta / f"{que}.flac", x, sr)

    def esperar(self) -> dict:
        """{instrumento: archivo y ganancia}. Vacío si no se ha podido: la conversión sigue siendo buena."""
        try:
            return {q: {"archivo": f"{self.carpeta.name}/{q}.flac", "ganancia": round(t.result(), 6)} for q, t in self._tareas.items()}
        except Exception:
            traceback.print_exc()
            emitir("aviso", texto="No se han podido guardar los instrumentos separados. El MIDI está completo.")
            return {}
        finally:
            self._hilos.shutdown()


def transcribir(audio, sr: int, modo: str, idioma: str | None, avisar, avance=None, separadas: Separadas | None = None):
    """Devuelve (modo aplicado, pistas)."""
    import numpy as np
    from atm import modelos as m

    def solo_contando(que: str, x, separado: bool):
        """Lo mismo que `solo`, contado paso a paso para la pantalla de conversión."""
        textos = {"voz": "Transcribiendo la voz", "piano": "Transcribiendo el piano", "bateria": "Transcribiendo la batería",
                  "guitarra": "Transcribiendo la guitarra", "bajo": "Transcribiendo el bajo", "saxo": "Transcribiendo el saxo"}
        va = avance.empezar(que, textos.get(que, "Transcribiendo sintes, cuerdas y vientos"))
        pistas = (m.voz(x, sr, idioma, progreso=va) if que == "voz" else m.piano(x, sr, va, separado) if que == "piano"
                  else m.alta_resolucion(x, sr, que, va) if que in ("guitarra", "bajo", "saxo")
                  else m.bateria(x, sr, va) if que == "bateria" else m.otros(x, sr, va))
        pistas = pistas if isinstance(pistas, list) else [pistas]
        for p in pistas:
            p.de, p.modelo = que, avance.modelo(que)
        avance.acabar(que, pistas=[{"nombre": p.nombre, "notas": len(p.notas)} for p in pistas if p.notas])
        return pistas

    def tramo(a: float, b: float, texto: str):
        avisar(a, texto)
        return lambda x: avisar(a + (b - a) * x, texto)

    def solo(que: str, x, a: float, b: float, separado: bool = False):
        if avance:
            return solo_contando(que, x, separado)
        if que == "voz":
            return [m.voz(x, sr, idioma, progreso=tramo(a, b, "Transcribiendo la voz"))]
        if que == "piano":
            return [m.piano(x, sr, tramo(a, b, "Transcribiendo el piano"), separado)]
        if que in ("guitarra", "bajo", "saxo"):
            return [m.alta_resolucion(x, sr, que, tramo(a, b, "Transcribiendo: " + que))]
        if que == "bateria":
            return [m.bateria(x, sr, tramo(a, b, "Transcribiendo la batería"))]
        return m.otros(x, sr, tramo(a, b, "Transcribiendo sintes, cuerdas y vientos"))

    final = ("tempo", "escribir")
    if avance:
        avance.usar(m.equipo())
        avance.acabar("preparar")
    if modo not in ("auto", "cancion"):
        return modo, solo(modo, audio, 0.05, 0.9)

    if (minutos := audio.shape[1] / sr / 60) > (caben := m.caben_minutos()):
        raise Explicado(f"Un audio de {minutos:.0f} minutos no cabe en la memoria de este ordenador. Divídelo en partes de {max(1, int(caben))} minutos como mucho.")
    stems = m.separar(audio, 2, avance.empezar("separar", "Separando los instrumentos") if avance else tramo(0.05, 0.35, "Separando los instrumentos"))
    energia = {k: float(np.mean(v ** 2)) for k, v in stems.items()}
    total = sum(energia.values()) + 1e-12
    destino = {"vocals": "voz", "piano": "piano", "guitar": "guitarra", "bass": "bajo", "drums": "bateria",
               "other": "otro"}
    if modo == "auto":
        mayor = max(energia, key=energia.get)
        if energia[mayor] / total > 0.93:
            que = destino[mayor]
            if que != "otro" or m.hay_otros():
                if avance:
                    avance.acabar("separar", [que, *final], encontrados=1)
                return que, solo(que, audio, 0.4, 0.9)  # un solo instrumento: se usa el audio original

    activos = [k for k in ("vocals", "guitar", "piano", "other", "bass", "drums")
               if energia[k] / total > 10 ** (-3.0)]
    if "other" in activos and not m.hay_otros():
        activos.remove("other")
        emitir("aviso", texto="Falta el modelo de sintes, cuerdas y vientos: esa parte no se ha convertido.")
    if avance:
        avance.acabar("separar", [*(destino[k] for k in activos), *final], encontrados=len(activos))
    if separadas:
        for k in activos:
            separadas.guardar(destino[k], stems[k], sr)
    pistas = []
    for i, k in enumerate(activos):
        a, b = 0.35 + 0.5 * i / len(activos), 0.35 + 0.5 * (i + 1) / len(activos)
        pistas += solo(destino[k], stems[k], a, b, separado=True)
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
    ruido = np.random.default_rng(0).standard_normal(sr).astype(np.float32)  # más largo que cualquier golpe
    for p in pistas:
        for q in p.notas:
            a = int(q.inicio * sr)
            if a >= n:
                continue
            g = (q.vel / 127) ** 1.5 * 0.2
            if p.bateria:
                largo = {36: 0.18, 38: 0.12, 47: 0.2, 42: 0.04, 37: 0.04, 39: 0.1, 51: 0.35, 49: 0.5}.get(q.tono, 0.25)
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
              bpm: float | None = None, avisar=lambda x, t: None, escucha: Path | None = None,
              tempo: float | None = None, bend: int | None = 2, detalle: bool = False, separadas: Path | None = None,
              tiempos: Path | None = None) -> dict:
    """Con `detalle`, cuenta cada paso y calcula lo que falta. Con `separadas`, guarda ahí los instrumentos. Las notas son las mismas."""
    from atm import base, midi
    t0 = time.time()
    avisar(0.01, "Leyendo el audio")
    sr = 44100
    audio = base.cargar_audio(entrada, sr)
    dur = audio.shape[1] / sr
    if dur < 0.2:
        raise Explicado("El audio es demasiado corto.")
    if float(abs(audio).max()) < 1e-4:
        raise Explicado("El audio está en silencio.")
    volumen = 2 ** 0.5 if base.es_mono(entrada) else 1.0  # FFmpeg baja 3 dB al pasar de mono a estéreo
    guardadas = Separadas(separadas, volumen) if separadas else None
    avance = None
    if detalle:
        from atm.avance import Avance
        avance = Avance(avisar, dur, emitir, tiempos or base.RAIZ / "motor" / "tiempos.json")
    bien = False
    try:
        if avance:
            avance.planear(["preparar", *(("separar",) if modo in ("auto", "cancion") else (modo,)), "tempo", "escribir"], sin_saber=modo in ("auto", "cancion"))
            avance.empezar("preparar", "Preparando los modelos")
        datos = _convertir(entrada, salida, modo, idioma, bpm, avisar, escucha, tempo, bend, audio, sr, dur, volumen, t0, avance, guardadas)
        bien = True
        return datos
    finally:
        if avance:
            avance.terminar(bien)


def _convertir(entrada, salida, modo, idioma, bpm, avisar, escucha, tempo, bend, audio, sr, dur, volumen, t0, avance, guardadas) -> dict:
    from atm import midi
    aplicado, pistas = transcribir(audio, sr, modo, idioma, avisar, avance, guardadas)
    if not any(p.notas for p in pistas):
        raise Explicado("No se ha encontrado ninguna nota.")
    if avance:
        avance.empezar("tempo", "Detectando el tempo")
    else:
        avisar(0.92, "Detectando el tempo")
    ritmo = midi.detectar_ritmo(audio, sr)
    comun = dict(bpm=bpm, nombre=entrada.stem, duracion=dur, ataques=[n.inicio for p in pistas for n in p.notas])
    automatica = midi.Rejilla(*ritmo, **comun)
    rej = midi.Rejilla(*ritmo, manual=tempo, **comun) if tempo else automatica
    if avance:
        avance.acabar("tempo", bpm=round(rej.bpm, 2) if rej.origen != "ninguno" else None)
        avance.empezar("escribir", "Escribiendo el MIDI")
    else:
        avisar(0.97, "Escribiendo el MIDI")
    nombre = re.sub(r'[<>:"/\\|?*]', "_", entrada.stem)
    # Nunca se pisa una conversión anterior.
    k = 1
    while True:
        s = f" ({k})" if k > 1 else ""
        fiel, cuant = salida / f"{nombre} - fiel{s}.mid", salida / f"{nombre} - cuantizado{s}.mid"
        if not fiel.exists() and not cuant.exists():
            break
        k += 1
    # La versión fiel se escribe al tempo del proyecto: al soltarla en el DAW coincide con el audio.
    midi.escribir(pistas, fiel, bpm or rej.bpm, rej.compas, en_pulsos=False, rango=bend, total=round(dur, 3))
    midi.escribir(midi.cuantizar(pistas, rej), cuant, rej.bpm, rej.compas, en_pulsos=True, bends=False, total=rej.pulso(round(dur, 3)))
    datos = {
        "modo": aplicado, "duracion": round(dur, 3), "bpm": round(rej.bpm, 3), "compas": rej.compas,
        "tempo_detectado": rej.origen != "ninguno", "tempo_estable": rej.estable, "tempo_origen": rej.origen,
        "fiel": str(fiel), "cuantizado": str(cuant), "segundos": round(time.time() - t0, 1), "formato": 2,
        # Pulsos en segundos: el compás n empieza en el pulso i con i + desfase = (n - 1) * compas, como en el MIDI cuantizado.
        "pulsos": [round(float(x), 4) for x in rej.t] if rej.origen != "ninguno" else [], "desfase": int(rej.desfase),
        "ritmo": {**rej.ritmo, "auto": {"pulsos": automatica.t.tolist(), "periodo": automatica.periodo, "desfase": int(automatica.desfase),
                                        "compas": automatica.compas, "origen": automatica.origen, "estable": bool(automatica.estable)}},
        "pistas": [{"nombre": p.nombre, "bateria": p.bateria, "programa": p.programa,
                    "notas": [[float(n.inicio), float(n.fin), n.tono, n.vel] for n in p.notas],
                    # Aparte de las notas, para que las versiones anteriores del plugin sigan leyéndolas.
                    "exactos": [None if n.exacto is None else round(n.exacto, 3) for n in p.notas]
                    if any(n.exacto is not None for n in p.notas) else [],
                    "curvas": {str(i): [[float(t), float(d)] for t, d in n.curva]
                               for i, n in enumerate(p.notas) if n.curva},
                    "pedal": [[float(x), float(y)] for x, y in p.pedal]} for p in pistas],
    }
    if escucha:
        try:
            escribir_escucha(escucha, audio * volumen if volumen != 1 else audio, sr, pistas)
            datos["escucha"] = str(escucha)
        except Exception:  # el MIDI ya está hecho: no se pierde por el audio de comprobación
            traceback.print_exc()
            emitir("aviso", texto="No se ha podido preparar la escucha. El MIDI está completo.")
    if avance:
        for p, d in zip(pistas, datos["pistas"]):
            d["de"], d["modelo"] = p.de, p.modelo
        datos["equipo"], datos["separadas"] = avance.equipo, guardadas.esperar() if guardadas else {}
        avance.acabar("escribir")
    return datos


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("entrada", type=Path)
    ap.add_argument("--salida", type=Path, default=None, help="carpeta de destino (por defecto, la del audio)")
    ap.add_argument("--modo", choices=MODOS, default="auto")
    ap.add_argument("--idioma", choices=("en", "ja", "yue", "zh"), default=None)
    ap.add_argument("--bpm", type=float, default=None, help="tempo del proyecto")
    ap.add_argument("--tempo", type=float, default=None, help="tempo exacto del audio: manda sobre cualquier otro")
    ap.add_argument("--bend", choices=("auto", "2", "12", "24", "48"), default="2",
                    help="rango de pitch bend en semitonos; el instrumento debe tener el mismo")
    ap.add_argument("--escucha", type=Path, default=None, help="WAV con el original y el MIDI sintetizado")
    ap.add_argument("--detalle", action="store_true", help="cuenta cada paso, con su modelo, y lo que falta")
    ap.add_argument("--separadas", type=Path, default=None, help="carpeta donde guardar los instrumentos separados (con --detalle)")
    ap.add_argument("--tiempos", type=Path, default=None, help="archivo donde se aprende lo que tarda cada paso en este ordenador (con --detalle)")
    ap.add_argument("--json", type=Path, default=None, help="guarda aquí las notas y los datos del resultado")
    a = ap.parse_args()
    if a.tempo is not None and not 10 <= a.tempo <= 1000:
        ap.error("el tempo debe estar entre 10 y 1000")
    atar_hijos()
    try:
        r = convertir(a.entrada, a.salida or a.entrada.parent, a.modo, a.idioma, a.bpm,
                      lambda x, t, quedan=None: emitir("progreso", valor=round(x, 3), texto=t,
                                                       **({} if quedan is None else {"quedan": round(quedan, 1)})), a.escucha, a.tempo,
                      None if a.bend == "auto" else int(a.bend), a.detalle, a.separadas if a.detalle else None, a.tiempos)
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
        elif isinstance(e, MemoryError) or "not enough memory" in texto.lower():
            texto = "El ordenador se ha quedado sin memoria. Cierra otros programas o divide el audio en partes más cortas."
        elif isinstance(e, OSError) and e.errno == 28:
            texto = "No queda sitio en el disco. Libera espacio y vuelve a intentarlo."
        elif not isinstance(e, Explicado):
            texto = "La conversión ha fallado por un error interno. El detalle está en AudioToMidi.log, en la carpeta temporal de Windows."
        emitir("error", texto=texto)
        return 1


if __name__ == "__main__":
    sys.exit(main())
