"""Red propia de batería: escucha cada golpe dentro del ritmo y distingue 19 piezas.

Se apoya en ADTOF (recibe su estado interno) y se entrenó con ritmos fabricados a partir de interpretaciones humanas,
cajas de ritmos, baterías acústicas y percusión real. Cómo se hizo y cuánto gana: docs/wavidi_reconocimiento.md.
"""
from __future__ import annotations

import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F

from .base import MODELOS

CLASES = ("kick", "snare", "rim", "clap", "tom", "chh", "ohh", "ride", "crash", "cowbell", "conga", "bongo", "shaker",
          "tamb", "wood", "triangle", "guiro", "timbale", "agogo")
# Familia de cada pieza de la batería: 0 bombo, 1 caja, 2 charles, 3 tom, 4 platos.
FAMILIA = np.array([0, 1, 1, 1, 3, 2, 2, 4, 4])
PRIMERA_PERCUSION = len(FAMILIA)
BANDAS = 84


class Oido(nn.Module):
    def __init__(self, bandas: int = BANDAS, extra: int = 125, n: int = len(CLASES), d: int = 128):
        super().__init__()

        def capa(a: int, b: int, k: int) -> list[nn.Module]:
            return [nn.Conv2d(a, b, 3, padding=1), nn.BatchNorm2d(b), nn.ReLU(), nn.MaxPool2d((1, k))]

        self.cnn = nn.Sequential(*capa(2, 16, 3), *capa(16, 32, 2), *capa(32, 48, 2))
        self.a = nn.Linear(48 * (bandas // 3 // 2 // 2), d)
        self.b = nn.Linear(extra, d)
        self.drop = nn.Dropout(0.15)
        self.t = nn.ModuleList([nn.Conv1d(d, d, 5, padding=2 * k, dilation=k) for k in (1, 2, 4, 8, 16)])
        self.nr = nn.ModuleList([nn.GroupNorm(8, d) for _ in self.t])
        self.sal = nn.Linear(d, n)

    def forward(self, x: torch.Tensor, e: torch.Tensor) -> torch.Tensor:
        dx = F.pad(x[:, 1:] - x[:, :-1], (0, 0, 1, 0))
        h = self.cnn(torch.stack([x, dx], 1))
        h = torch.relu(self.a(h.permute(0, 2, 1, 3).flatten(2)) + self.b(e)).transpose(1, 2)
        for c, n in zip(self.t, self.nr):
            h = h + self.drop(torch.relu(n(c(h))))
        return self.sal(h.transpose(1, 2))


def _nivel(s: np.ndarray) -> np.ndarray:
    """Iguala el volumen de un espectro log10(1+m): los golpes fuertes quedan siempre a la misma altura."""
    m = 10.0 ** s.astype("float32") - 1
    # Con suelo: una pista casi muda (restos de la separación) no se sube hasta parecer una batería.
    p = max(np.percentile(m.max(1), 99), 2.5)
    return np.log10(1 + m * (10 ** 1.6 / p)).astype("float32")


# La tarjeta gráfica no admite más de 65.535 tramas seguidas en la red de ADTOF: con diez minutos y pico, fallaba.
TROZO, MARGEN = 60000, 2000  # diez minutos, con veinte segundos de más a cada lado que se tiran


def a_trozos(f, n: int) -> np.ndarray:
    """f(a, b) para las n tramas, entero si cabe. Si no, a trozos que se solapan y de los que solo se usa el centro."""
    if n <= TROZO:
        return f(0, n)
    partes = []
    for a in range(0, n, TROZO - 2 * MARGEN):
        b, i = min(n, a + TROZO - 2 * MARGEN), max(0, a - MARGEN)
        partes.append(f(i, min(n, b + MARGEN))[a - i:b - i])
    return np.concatenate(partes)


def escuchar(espectro: np.ndarray, adtof: nn.Module, dev: str) -> np.ndarray | None:
    """Probabilidad de ataque de cada pieza cada 10 ms (tramas x 19). None si falta el modelo."""
    ruta = MODELOS / "oido_bateria.pt"
    if not ruta.is_file():
        return None
    entero = _nivel(espectro)
    pesos = torch.load(ruta, map_location="cpu", weights_only=True)
    return a_trozos(lambda a, b: _escuchar(entero[a:b], adtof, pesos, dev), len(entero))


def _escuchar(x: np.ndarray, adtof: nn.Module, pesos: list, dev: str) -> np.ndarray:
    guardado = {}
    gancho = adtof.output_layer.register_forward_pre_hook(lambda _, i: guardado.__setitem__("h", i[0]))
    try:
        with torch.inference_mode():
            y = adtof(torch.from_numpy(x)[None, ..., None].to(dev))
            e = torch.cat([guardado["h"], torch.logit(y, 1e-4) / 4], 2).float()
    finally:
        gancho.remove()
    suma = 0
    with torch.inference_mode():
        for p in pesos:
            red = Oido()
            red.load_state_dict(p)
            red.to(dev).eval()
            suma = suma + torch.sigmoid(red(torch.from_numpy(x)[None].to(dev), e))[0].cpu().numpy()
    return suma / len(pesos)


# --- Decisiones: qué golpes hay y cómo se llama cada uno. Valores elegidos en docs/wavidi_reconocimiento.md --------
# Por familia (bombo, caja, charles, tom, platos): cuánto pesa ADTOF frente a la red propia, y umbral.
FUSION = ((0.3, 0.22), (0.3, 0.30), (0.3, 0.18), (0.15, 0.26), (0.6, 0.26))
# Percusión: umbral de golpe, peso de lo ya oído en la pista, apoyo mínimo de cada instrumento y golpes mínimos.
PERCUSION = (0.4, 2.0, 0.6, 4)


def _logit(p: np.ndarray) -> np.ndarray:
    p = np.clip(p.astype(float), 1e-4, 1 - 1e-4)
    return np.log(p / (1 - p))


def _picos(act: np.ndarray, umbral: float) -> list[float]:
    from adtof_pytorch import PeakPicker
    x = np.ascontiguousarray(act[:, None], "float32")
    return [float(t) for t in PeakPicker(thresholds=[float(umbral)], fps=100).pick(x, labels=[0])[0][0]]


def familias(adtof: np.ndarray, red: np.ndarray, ajuste=FUSION) -> list[list[float]]:
    """Tiempos de los golpes de cada familia. `adtof`: tramas x 5 en el orden de FAMILIA; `red`: tramas x 19."""
    n = min(len(adtof), len(red))
    sal = []
    for f, (peso, umbral) in enumerate(ajuste):
        propia = red[:n, np.flatnonzero(FAMILIA == f)].max(1)
        z = peso * _logit(adtof[:n, f]) + (1 - peso) * _logit(propia)
        sal.append(_picos(1 / (1 + np.exp(-z)), umbral))
    return sal


def cerca(red: np.ndarray, t: float, margen: int = 3) -> np.ndarray:
    """Lo más que ha sonado cada pieza alrededor de un instante."""
    i = int(round(t * 100))
    return red[max(0, i - margen):i + margen + 1].max(0)


def percusion(red: np.ndarray, ajuste=PERCUSION) -> list[tuple[float, int]]:
    """(tiempo, clase) de los golpes de percusión. Los dudosos se resuelven con lo que mejor se ha oído en la pista."""
    umbral, memoria, apoyo, minimo = ajuste
    q = red[:, PRIMERA_PERCUSION:]
    ev = _picos(1 - np.prod(1 - q, 1), umbral)
    if len(ev) < minimo:
        return []
    w = np.stack([cerca(q, t, 2) for t in ev])
    pista = np.sort(w, 0)[-max(3, len(w) // 4):].mean(0)
    if pista.max() < 0.3:
        return []
    nota = np.log(w + 1e-4) + memoria * np.log(pista + 1e-3)
    nota[:, pista < apoyo * max(0.5, pista.max())] = -99
    return [(t, PRIMERA_PERCUSION + int(j)) for t, j in zip(ev, nota.argmax(1))]


def sin_repetir(notas: list, perc: list, red: np.ndarray, dominio: float = 1.0) -> list:
    """Quita los golpes de batería que son en realidad percusión: coinciden con ella y la red la oye con más claridad."""
    familia = {36: 0, 38: 1, 42: 2, 47: 3, 49: 4}
    tp = np.array([n.inicio for n in perc])
    sal = []
    for n in notas:
        if len(tp) and (d := np.abs(tp - n.inicio)).min() < 0.04:
            p = cerca(red, n.inicio)
            if p[:PRIMERA_PERCUSION][FAMILIA == familia[n.tono]].max() < dominio * p[perc[int(d.argmin())].tono]:
                continue
        sal.append(n)
    return sal


# Nota de la familia -> piezas posibles y su nota GM.
_PIEZAS = {38: {1: 38, 2: 37, 3: 39}, 42: {5: 42, 6: 46}, 49: {7: 51, 8: 49}}
_PALMAS = 3
PALMAS_ENCIMA = 0.5


def nombrar(notas: list, red: np.ndarray) -> None:
    """Caja, aro o palmas; charles cerrado o abierto; ride o crash. Las palmas pueden sonar a la vez que la caja."""
    from dataclasses import replace
    for n in list(notas):
        if n.tono in _PIEZAS:
            p, op, familia = cerca(red, n.inicio), _PIEZAS[n.tono], n.tono
            mejor = max(op, key=lambda k: p[k])
            n.tono = op[mejor]
            if familia == 38 and mejor != _PALMAS and p[_PALMAS] > PALMAS_ENCIMA:
                notas.append(replace(n, tono=op[_PALMAS]))
