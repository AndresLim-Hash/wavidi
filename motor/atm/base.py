"""Tipos comunes, rutas y carga de audio."""
from __future__ import annotations

import os
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

RAIZ = Path(__file__).resolve().parents[2]
MODELOS = RAIZ / "modelos"
VENDOR = RAIZ / "vendor"

# Todo queda dentro del proyecto: tampoco las cachés de las librerías salen de aquí.
os.environ.setdefault("TORCH_HOME", str(MODELOS / "torch"))
os.environ.setdefault("HF_HUB_DISABLE_TELEMETRY", "1")

for _p in ("GAME", "ADTOF-pytorch/src", "piano_transcription_inference", "bs-roformer-infer/src",
           "beat_this", "muscriptor"):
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


def dispositivo() -> str:
    import torch
    return "cuda" if torch.cuda.is_available() else "cpu"


def liberar() -> None:
    import gc
    import torch
    gc.collect()
    if torch.cuda.is_available():
        torch.cuda.empty_cache()


def cargar_audio(ruta: str | Path, sr: int = 44100) -> np.ndarray:
    """Decodifica cualquier formato con FFmpeg. Devuelve float32 [2, muestras]."""
    import imageio_ffmpeg
    ruta = Path(ruta)
    if not ruta.is_file():
        raise FileNotFoundError(f"No existe el archivo: {ruta}")
    orden = [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-nostdin", "-i", str(ruta), "-map", "0:a:0",
             "-ac", "2", "-af", f"aresample={sr}:resampler=swr:filter_size=64:cutoff=0.97",
             "-f", "f32le", "-"]
    p = subprocess.run(orden, capture_output=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if p.returncode or not p.stdout:
        raise ValueError("No se pudo leer el audio: " + p.stderr.decode("utf-8", "replace").strip()[:300])
    return np.frombuffer(p.stdout, np.float32).reshape(-1, 2).T.copy()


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
