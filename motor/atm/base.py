"""Tipos comunes, rutas y carga de audio."""
from __future__ import annotations

import functools
import os
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

from .errores import Explicado

RAIZ = Path(__file__).resolve().parents[2]
MODELOS = RAIZ / "modelos"
VENDOR = RAIZ / "vendor"

# Todo queda dentro del proyecto: tampoco las cachés de las librerías salen de aquí.
os.environ.setdefault("TORCH_HOME", str(MODELOS / "torch"))
os.environ.setdefault("HF_HUB_DISABLE_TELEMETRY", "1")
# Salvo lo que compila Numba, que por defecto va junto a cada librería: con el motor en Archivos de programa no se puede escribir
# ahí, y en Windows no da error: se queda probando nombres de archivo sin fin.
_cache = Path.home() / "Library/Caches" if sys.platform == "darwin" else os.environ.get("LOCALAPPDATA") or tempfile.gettempdir()
os.environ.setdefault("NUMBA_CACHE_DIR", str(Path(_cache) / "Blackpanda/WAVIDI/numba"))

for _p in ("GAME", "ADTOF-pytorch/src", "piano_transcription_inference", "bs-roformer-infer/src",
           "beat_this"):
    _r = str(VENDOR / _p)
    if _r not in sys.path:
        sys.path.append(_r)


@dataclass
class Nota:
    inicio: float
    fin: float
    tono: int
    vel: int = 80
    # Curva de afinación opcional: [(segundos, desviación en semitonos respecto a `tono`)].
    curva: list[tuple[float, float]] | None = None
    exacto: float | None = None  # tono con decimales, si el modelo lo da


@dataclass
class Pista:
    nombre: str
    programa: int = 0
    bateria: bool = False
    notas: list[Nota] = field(default_factory=list)
    # Pedal de resonancia: [(inicio, fin)].
    pedal: list[tuple[float, float]] = field(default_factory=list)


@functools.cache
def dispositivo() -> str:
    """La tarjeta gráfica, si de verdad puede con los modelos: una demasiado antigua aparece, pero falla en la primera cuenta."""
    import torch
    if not torch.cuda.is_available():
        return "cpu"
    try:
        (torch.ones(8, device="cuda") * 2).sum().item()
        return "cuda"
    except Exception as e:
        print(f"La tarjeta gráfica no sirve para estos modelos, se usa el procesador: {e}")
        os.environ["CUDA_VISIBLE_DEVICES"] = "-1"  # también para el proceso de YourMT3+
        return "cpu"


def liberar() -> None:
    import gc
    import torch
    gc.collect()
    if torch.cuda.is_available():
        torch.cuda.empty_cache()


def _ffmpeg() -> str:
    """El FFmpeg incluido. La comprobación de imageio_ffmpeg lo arranca para probarlo y puede fallar con el equipo cargado."""
    import imageio_ffmpeg
    for f in (Path(imageio_ffmpeg.__file__).parent / "binaries").glob("ffmpeg*"):
        return str(f)
    return imageio_ffmpeg.get_ffmpeg_exe()


def memoria_total() -> float:
    """Memoria del ordenador, en GB."""
    if os.name != "nt":
        try:
            return os.sysconf("SC_PHYS_PAGES") * os.sysconf("SC_PAGE_SIZE") / 2**30
        except (ValueError, OSError):
            return float("inf")
    import ctypes

    class Estado(ctypes.Structure):
        _fields_ = [("largo", ctypes.c_uint32), ("carga", ctypes.c_uint32)] + [(n, ctypes.c_uint64) for n in "total libre c d e f g".split()]

    e = Estado(largo=ctypes.sizeof(Estado))
    return e.total / 2**30 if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(e)) else float("inf")


def caben_minutos() -> float:
    """El audio más largo que se puede separar aquí. Medido con una hora: los seis instrumentos están enteros en la memoria a la vez.
    Van 0,3 GB por minuto; aparte, 3 GB de los modelos y otros 2 de Windows y el DAW."""
    return max(0.0, (memoria_total() - 5.0) / 0.3)


def cargar_audio(ruta: str | Path, sr: int = 44100) -> np.ndarray:
    """Decodifica cualquier formato con FFmpeg. Devuelve float32 [2, muestras]."""
    ruta = Path(ruta)
    if not ruta.is_file():
        raise FileNotFoundError(f"No existe el archivo: {ruta}")
    orden = [_ffmpeg(), "-v", "error", "-nostdin", "-i", str(ruta), "-map", "0:a:0",
             "-ac", "2", "-af", f"aresample={sr}:resampler=swr:filter_size=64:cutoff=0.97",
             "-f", "f32le", "-"]
    p = subprocess.run(orden, capture_output=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if p.returncode or not p.stdout:
        detalle = p.stderr.decode("utf-8", "replace")
        if "matches no streams" in detalle:
            raise Explicado("Este archivo no tiene sonido.")
        print(detalle)  # al registro: para quien usa el plugin no dice nada útil
        raise Explicado("No se pudo leer el audio. Puede estar dañado o en un formato que no se admite.")
    return np.frombuffer(p.stdout, np.float32).reshape(-1, 2).T.copy()


def es_mono(ruta: str | Path) -> bool:
    """El archivo tiene un solo canal. FFmpeg lo reparte entre los dos lados y cada uno queda 3 dB por debajo del original."""
    p = subprocess.run([_ffmpeg(), "-hide_banner", "-nostdin", "-i", str(ruta)], capture_output=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    for linea in p.stderr.decode("utf-8", "replace").splitlines():
        if "Stream #" in linea and "Audio:" in linea:
            return ", mono" in linea or ", 1 channels" in linea
    return False


def a_mono(audio: np.ndarray, sr: int, destino: int) -> np.ndarray:
    import soxr
    x = audio.mean(axis=0) if audio.ndim == 2 else audio
    return x.astype(np.float32) if sr == destino else soxr.resample(x, sr, destino, "VHQ").astype(np.float32)


def velocidades(notas: list[Nota], mono: np.ndarray, sr: int) -> None:
    """Estima la velocity a partir de la energía real en el ataque (modelos que no la predicen)."""
    if not notas:
        return
    niveles = []
    for n in notas:
        a = max(0, int((n.inicio - 0.01) * sr))
        b = max(a + 1, int(min(n.fin, n.inicio + 0.12) * sr) + 1)
        t = mono[a:b]
        niveles.append(20 * np.log10(np.sqrt(np.mean(t * t)) + 1e-7) if len(t) else -140.0)
    d = np.array(niveles)
    ref = np.percentile(d, 95)
    for n, x in zip(notas, d):
        # 40 dB de margen dinámico entre velocity 20 y 112.
        n.vel = int(np.clip(round(112 + (x - ref) * 92 / 40), 20, 127))
