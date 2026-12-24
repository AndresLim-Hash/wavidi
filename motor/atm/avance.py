"""Cuánto lleva una conversión y cuánto le falta.

La barra mide tiempo, no pasos: cada paso cuenta lo que se espera que tarde en este ordenador. Lo que tarda de verdad se apunta
al terminar y corrige la siguiente. Nada de esto toca lo que hacen los modelos: solo se cuentan las veces que se les llama.
"""
from __future__ import annotations

import json
import os
import statistics
import threading
import time
from contextlib import contextmanager
from pathlib import Path

from .base import RAIZ

# id -> (nombre, modelo, segundos fijos, segundos por segundo de audio). Los tiempos son los de una RTX 3060; donde sean otros, se aprenden.
PASOS = {
    "preparar": ("Preparar los modelos", "", 1.7, 0.0),
    "separar": ("Separar los instrumentos", "BS-RoFormer", 7.9, 0.129),
    "voz": ("Voz", "GAME y CREPE", 10.0, 0.240),
    "guitarra": ("Guitarra", "CRNN de alta resolución", 4.5, 0.063),
    "piano": ("Piano", "Transkun V2", 3.9, 0.032),
    "otro": ("Otros instrumentos", "YourMT3+ y Basic Pitch", 19.2, 0.037),
    "bajo": ("Bajo", "CRNN de alta resolución", 2.3, 0.180),
    "saxo": ("Saxo", "CRNN de alta resolución", 2.3, 0.180),
    "bateria": ("Batería", "ADTOF y red propia", 0.4, 0.010),
    "tempo": ("Tempo", "Beat This!", 1.0, 0.002),
    "escribir": ("Escribir el MIDI", "", 0.1, 0.021),
}
# En estos, lo que dice el modelo que lleva hecho es proporcional al tiempo. En los demás hay partes que no se pueden contar.
_PAREJOS = {"separar", "piano", "guitarra"}
_INSTRUMENTOS = ("voz", "guitarra", "piano", "otro", "bajo", "bateria")


@contextmanager
def contar(objeto, funcion: str, total: int, progreso):
    """Avisa cada vez que termina una llamada a `objeto.funcion`: una por trozo de audio. Lo que entra y sale no se toca."""
    original, hechos = getattr(objeto, funcion), 0

    def contada(*a, **k):
        nonlocal hechos
        r = original(*a, **k)
        hechos += 1
        progreso(min(1.0, hechos / max(1, total)))
        return r

    propia = vars(objeto).get(funcion)
    setattr(objeto, funcion, contada)
    try:
        yield
    finally:
        if propia is None:
            delattr(objeto, funcion)
        else:
            setattr(objeto, funcion, propia)


class Avance:
    """`avisar(valor, texto, quedan)` recibe la barra, de 0 a 1, y los segundos que faltan (None si aún no se sabe)."""

    def __init__(self, avisar, duracion: float, detalle=None, tiempos: Path | None = None):
        self._avisar, self._detalle = avisar, detalle or (lambda *a, **k: None)
        self.duracion, self.archivo, self.equipo = duracion, tiempos, ""
        self._cerrojo = threading.RLock()
        self._t0 = time.monotonic()
        self._plan: list[str] = []
        self._hechos: dict[str, float] = {}
        self._actual, self._desde, self._parte, self._cuando, self._texto = "", self._t0, 0.0, self._t0, ""
        self._valor, self._sin_saber = 0.01, False  # donde lo deja «Leyendo el audio»
        self._factores = self._leer()
        self._fin = threading.Event()
        self._reloj = threading.Thread(target=self._latir, daemon=True)
        self._reloj.start()

    # Lo que tardaron las anteriores, respecto a lo previsto en PASOS.
    def _leer(self) -> dict[str, float]:
        """Sin saber aún con qué se va a calcular (cargar PyTorch cuesta unos segundos), valen los del último que se usó."""
        try:
            todo = json.loads(self._donde().read_text(encoding="utf-8"))
            self.equipo = self.equipo or str(todo["ultimo"])
            d = todo[self.equipo]
            return {k: float(v) for k, v in d.items() if k in PASOS and 0.01 < float(v) < 1000}
        except Exception:  # no existe, está a medias o es de otra versión: se empieza de cero
            return {}

    def _donde(self) -> Path:
        """Hasta la 0.8.0 los tiempos se apuntaban en la carpeta del motor: lo aprendido allí sigue valiendo."""
        antes = RAIZ / "motor" / "tiempos.json"
        return antes if not self.archivo.is_file() and antes.is_file() else self.archivo

    def usar(self, equipo: str) -> None:
        """La tarjeta gráfica o el procesador con que se calcula: los tiempos de uno no sirven para otro."""
        with self._cerrojo:
            if equipo != self.equipo:
                self.equipo = equipo
                self._factores = self._leer()

    def _guardar(self) -> None:
        if self.archivo is None:
            return
        try:
            todo = json.loads(self._donde().read_text(encoding="utf-8"))
            assert isinstance(todo, dict)
        except Exception:
            todo = {}
        suyos = todo.get(self.equipo) if isinstance(todo.get(self.equipo), dict) else {}
        for k, s in self._hechos.items():
            nuevo = s / self._base(k)
            viejo = self._factores.get(k)
            suyos[k] = round(nuevo if viejo is None else 0.5 * viejo + 0.5 * nuevo, 4)
        todo[self.equipo], todo["ultimo"] = suyos, self.equipo
        tmp = self.archivo.with_suffix(f".{os.getpid()}.tmp")
        try:
            self.archivo.parent.mkdir(parents=True, exist_ok=True)
            tmp.write_text(json.dumps(todo), encoding="utf-8")
            os.replace(tmp, self.archivo)
        except OSError:  # sin permiso, o lo está usando otra conversión: solo se pierde el aprendizaje
            tmp.unlink(missing_ok=True)

    def _base(self, k: str) -> float:
        return PASOS[k][2] + PASOS[k][3] * self.duracion

    def _previsto(self, k: str) -> float:
        """Lo que se espera de un paso. Si nunca se ha hecho en este equipo, se estima por cómo van los demás."""
        f = self._factores.get(k)
        if f is None:
            f = statistics.median(self._factores.values()) if self._factores else 1.0
        return self._base(k) * f * self._marcha(k in self._factores)

    def _marcha(self, conocido: bool) -> float:
        """Cuánto más despacio va hoy: por ejemplo, si otro programa está usando la tarjeta gráfica."""
        largos = [k for k in self._hechos if self._base(k) > 10]
        esperado = sum(self._base(k) * self._factores.get(k, 1.0) for k in largos)
        if not esperado:
            return 1.0
        r = sum(self._hechos[k] for k in largos) / esperado
        return r ** 0.5 if conocido else r

    def planear(self, pasos, sin_saber: bool = False) -> None:
        """Los pasos que faltan. `sin_saber`: los instrumentos se conocerán al separar; mientras, se cuenta con todos."""
        with self._cerrojo:
            self._plan = [*self._hechos, *(p for p in pasos if p not in self._hechos)]
            self._sin_saber = sin_saber
        self._contar_plan()

    def _contar_plan(self) -> None:
        with self._cerrojo:
            lista = [{"id": p, "nombre": PASOS[p][0], "modelo": self.modelo(p)} for p in self._plan]
            if self._sin_saber:
                lista.insert(1 + self._plan.index("separar"), {"id": "", "nombre": "Transcribir lo que se encuentre", "modelo": ""})
        self._detalle("plan", pasos=lista)

    @staticmethod
    def modelo(paso: str) -> str:
        return PASOS[paso][1]

    def empezar(self, paso: str, texto: str):
        """Devuelve la función con la que el modelo dice por dónde va."""
        with self._cerrojo:
            self._actual, self._texto, self._parte = paso, texto, 0.0
            self._desde = self._cuando = time.monotonic()
        self._detalle("paso", id=paso, estado="ahora")
        self._emitir()

        def va(x: float) -> None:
            with self._cerrojo:
                if self._actual == paso:
                    self._parte, self._cuando = max(self._parte, float(x)), time.monotonic()
            self._emitir()
        return va

    def acabar(self, paso: str, siguen=None, **datos) -> None:
        """`siguen`: los pasos que quedan, si es ahora cuando se saben. Va todo a la vez: entre medias, la barra creería que falta poco."""
        with self._cerrojo:
            self._hechos[paso] = time.monotonic() - self._desde
            self._actual = ""
            if siguen is not None:
                self._plan, self._sin_saber = [*self._hechos, *siguen], False
        self._detalle("paso", id=paso, estado="hecho", segundos=round(self._hechos[paso], 1), **datos)
        if siguen is not None:
            self._contar_plan()
        self._emitir()

    def terminar(self, bien: bool) -> None:
        self._fin.set()
        self._reloj.join(2)
        if bien:
            self._guardar()

    def _latir(self) -> None:
        while not self._fin.wait(0.5):
            self._emitir()

    def _faltan(self) -> float:
        ahora = time.monotonic()
        pendientes = [p for p in self._plan if p not in self._hechos and p != self._actual]
        if self._sin_saber:
            pendientes += [p for p in _INSTRUMENTOS if p not in pendientes]
        s = sum(self._previsto(p) for p in pendientes)
        if self._actual:
            previsto, lleva = self._previsto(self._actual), ahora - self._desde
            if self._actual in _PAREJOS and self._parte > 0:
                medido = (self._cuando - self._desde) / self._parte
                previsto = (1 - self._parte) * previsto + self._parte * medido
            s += max(previsto - lleva, 0.05 * previsto)
        return s

    def _emitir(self) -> None:
        with self._cerrojo:
            if not self._texto:
                return
            lleva, faltan = time.monotonic() - self._t0, self._faltan()
            self._valor = max(self._valor, min(0.99, lleva / max(1e-3, lleva + faltan)))
            # Solo se dice lo que falta si se han cronometrado antes todos los pasos que quedan y ya se sabe cuáles son.
            sabido = not self._sin_saber and all(p in self._factores for p in self._plan if p not in self._hechos)
            self._avisar(self._valor, self._texto, faltan if sabido else None)
