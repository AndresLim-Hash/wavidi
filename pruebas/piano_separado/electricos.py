"""Pianos que no son de concierto, tocando MIDI de MAESTRO: el banco TimGM6mb (viene con pretty_midi) y modelos propios con timbre al azar.
    python electricos.py CARPETA   -> una muestra de 20 s de cada uno, para escucharlos"""
import csv, struct, sys
from pathlib import Path
import numpy as np
R = Path(__file__).parents[2]; sys.path.insert(0, str(R / "motor"))
SR = 44100; M = R / "datos/piano_separado/midi_zip/maestro-v3.0.0"
class Banco:                                                # lo justo de SF2: zonas, afinación, bucle y envolvente
    def __init__(s, ruta):
        b = Path(ruta).read_bytes(); c = {}; i = 12
        while i < len(b):
            n = struct.unpack("<I", b[i + 4:i + 8])[0]; j = i + 12
            while j < i + 8 + n: k = struct.unpack("<I", b[j + 4:j + 8])[0]; c[b[j:j + 4]] = b[j + 8:j + 8 + k]; j += 8 + k + k % 2
            i += 8 + n + n % 2
        s.x = np.frombuffer(c[b"smpl"], "<i2").astype("f4") / 32768; u = lambda k, f: list(struct.iter_unpack(f, c[k]))
        s.ph, s.pb, s.pg, s.ins, s.ib, s.ig, s.sh = u(b"phdr", "<20sHHHIII"), u(b"pbag", "<HH"), u(b"pgen", "<HH"), u(b"inst", "<20sH"), u(b"ibag", "<HH"), u(b"igen", "<HH"), u(b"shdr", "<20sIIIIIBbHH")
    def zonas(s, bolsas, gens, a, b, fin):
        g0, r = {}, []
        for z in range(a, b):
            g = dict(gens[bolsas[z][0]:bolsas[z + 1][0]])
            if fin in g: r.append({**g0, **g})
            elif z == a: g0 = g
        return r
    def programa(s, n):
        i = next(i for i, p in enumerate(s.ph) if p[1] == n and p[2] == 0); v = []
        for p in s.zonas(s.pb, s.pg, s.ph[i][3], s.ph[i + 1][3], 41): k = p[41]; v += [(p, z) for z in s.zonas(s.ib, s.ig, s.ins[k][1], s.ins[k + 1][1], 53)]
        return v
    def nota(s, prog, p, v, d):
        y = np.zeros((2, int((d + .3) * SR)), "f4"); t = np.arange(y.shape[1]) / SR; sg = lambda w: w - 65536 if w > 32767 else w
        for a, z in prog:
            if any(not (g.get(k, 0x7F00) & 255) <= q <= (g.get(k, 0x7F00) >> 8) for g in (a, z) for k, q in ((43, p), (44, v))): continue
            q = lambda k, w=0: sg(z.get(k, w & 65535)) + sg(a.get(k, 0)); h = s.sh[z[53]]; raiz = z.get(58, h[6]); raiz = h[6] if raiz > 127 else raiz
            paso = 2 ** (((p - raiz) * z.get(56, 100) + q(51) * 100 + q(52) + h[7]) / 1200) * h[5] / SR
            i0 = h[1] + sg(z.get(0, 0)); l0, l1 = h[3] + sg(z.get(2, 0)), h[4] + sg(z.get(3, 0)); f = i0 + t * SR * paso
            if z.get(54, 0) & 1 and l1 > l0: f = np.where(f >= l1, l0 + (f - l0) % (l1 - l0), f)
            k = np.minimum(f.astype(int), len(s.x) - 2); w = (s.x[k] + (f - k) * (s.x[k + 1] - s.x[k])) * (f < h[2] - 1); tc = lambda k: 2 ** (max(q(k, -12000), -12000) / 1200)
            db = np.minimum(np.maximum(t - tc(33) - tc(34) - tc(35), 0) / tc(36) * 100, q(37) / 10); e = np.minimum(t / max(tc(34), .001), 1) * 10 ** (-(db + q(48) * .04) / 20) * np.exp(-np.maximum(t - d, 0) / max(.02, min(tc(38) / 5, .1)))
            pan = np.clip(q(17) / 1000 + .5, 0, 1); y += (w * e * (v / 127) ** 2)[None] * np.array([[np.cos(pan * np.pi / 2)], [np.sin(pan * np.pi / 2)]], "f4")
        return y
BANCO = None; SF = {"sf_ep1": 4, "sf_ep2": 5, "sf_grande": 2, "sf_brillante": 1, "sf_cantina": 3, "sf_clavecin": 6, "sf_clavi": 7}
PROPIOS = ("rhodes", "wurli", "fm", "cp", "clavi")
def timbre(que, g):                                         # devuelve nota(tono, vel, dur) con los ajustes de este ejemplar
    global BANCO
    if que in SF:
        import pretty_midi; BANCO = BANCO or Banco(Path(pretty_midi.__file__).parent / "TimGM6mb.sf2"); prog = BANCO.programa(SF[que]); return lambda p, v, d: BANCO.nota(prog, p, v, d)
    T0, bri, gam, dst = g.uniform(1.2, 4), g.uniform(.3, 1), g.uniform(1, 2), g.uniform(0, 4); r = g.uniform(size=8); suelta = g.uniform(.02, .1)
    def nota(p, v, d):
        t = np.arange(int((d + .3) * SR)) / SR; f = 440 * 2 ** ((p - 69) / 12); w = 2 * np.pi * f * t; T = T0 * 2 ** (-(p - 60) / 20); u = (v / 127) ** gam; cae = np.exp(-t / T); alto = lambda k: float(f * k < 18000)
        if que == "rhodes":                                 # lengüeta + pastilla descentrada: cuanto más fuerte, más armónicos
            q = u * (.4 + 1.6 * bri) * cae * np.sin(w); c = .15 + .8 * r[0]; y = (np.tanh(q + c) - np.tanh(c)) / (1 - np.tanh(c) ** 2) + (.03 + .25 * r[1]) * u * alto(5 + 3 * r[2]) * np.sin(w * (5 + 3 * r[2])) * np.exp(-t / (.03 + .25 * r[3]))
        elif que == "wurli":
            q = u * (.8 + 2.5 * bri) * cae * np.sin(w); c = .3 * r[0]; y = q / (1 + .6 * np.abs(q + c)) + .5 * r[1] * u * q * np.abs(q) + .1 * r[2] * u * alto(4) * np.sin(4 * w) * np.exp(-t / .15)
        elif que == "fm":
            k = [1, 2, 7, 14][int(r[0] * 4)]; k = k if alto(k * 2) else 1; y = np.sin(w + (.3 + 1.5 * bri) * u * np.exp(-t / (T * .5)) * np.sin(w * (1 + .002 * r[1]))) * cae + (.1 + .5 * r[2]) * np.sin(w * 1.001 + (.2 + 1.2 * r[3]) * u * np.exp(-t / (.05 + .4 * r[4])) * np.sin(k * w)) * np.exp(-t / (T * .6))
            y *= u
        else:                                               # cuerda con pastilla: eléctrico de cola o clavinet
            B = (1e-4 + 6e-4 * r[0]) * 2 ** ((p - 60) / 14); n = np.arange(1, min(25, int(15000 / f)) + 1); pos = .06 + .4 * r[1]; cl = que == "clavi"; y = 0 * t
            for k in n: y += np.sin(w * k * np.sqrt(1 + B * k * k)) * abs(np.sin(np.pi * k * pos)) * k ** -(2.4 - 1.2 * bri - .5 * u) * np.exp(-t / T * (1 + (.25 if cl else .12) * k) * (2.2 if cl else 1))
            y *= u
        y = y * np.minimum(t / .0015, 1) * np.exp(-np.maximum(t - d, 0) / suelta); k = dst * (p - 60) / 200; return np.stack([y * (1 - k), y * (1 + k)]).astype("f4") if abs(k) < .3 else np.stack([y, y]).astype("f4")
    return nota
PIEZAS = {}
def toca(g, parte, que, largo=75.0):
    """Un tramo al azar de una pieza de esa parte de MAESTRO, transportado, con el timbre que se pida. -> audio, notas como en notas.json"""
    from notas import notas
    if parte not in PIEZAS: PIEZAS[parte] = [r for r in csv.DictReader(open(M / "maestro-v3.0.0.csv", encoding="utf-8")) if r["split"] == parte and float(r["duration"]) > largo + 10]
    f = PIEZAS[parte][int(g.integers(len(PIEZAS[parte])))]; n = np.array(notas(M / f["midi_filename"], g.uniform(0, float(f["duration"]) - largo), largo), float); s = int(g.integers(-4, 5))
    n[n[:, 2] > 0, 2] += s; lim = (28, 96) if "clav" not in que else (30, 88); n = n[(n[:, 2] < 0) | ((n[:, 2] >= lim[0]) & (n[:, 2] <= lim[1]))]
    toque = timbre(que, g); y = np.zeros((2, int((largo + 10) * SR)), "f4")
    for a, b, p, v, on, _ in n:
        if p < 0 or not on: continue                        # lo que ya sonaba al empezar no se oye: tampoco se apunta
        w = toque(int(p), int(v), min(b - a, 9.)); i = int(a * SR); y[:, i:i + w.shape[1]] += w[:, : y.shape[1] - i]
    n = n[(n[:, 2] < 0) | (n[:, 4] > 0)]; return y[:, : int(largo * SR)], n
if __name__ == "__main__":
    import soundfile as sf; from examina import oye, cuenta, f1, refs
    D = Path(sys.argv[1]); D.mkdir(exist_ok=True, parents=True)
    for i, q in enumerate((*SF, *PROPIOS)):
        y, n = toca(np.random.default_rng(i), "validation", q, 25.0); y = y / np.abs(y).max() * .5; sf.write(D / f"{q}.wav", y.T, SR); c = cuenta(refs(n), oye(y, SR)); print(q, f"{int(c[1])} notas, Transkun F1 {f1(c):.3f} P {c[0] / max(1, c[2]):.2f} R {c[0] / c[1]:.2f}", flush=True)
