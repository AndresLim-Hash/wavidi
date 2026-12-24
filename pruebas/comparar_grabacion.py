"""Compara una grabación de la salida de WAVIDI hecha en un DAW con la región del audio que estaba en bucle.
Uso: comparar_grabacion.py grabacion.wav escucha.wav proyecto.als"""
import binascii, gzip, re, struct, sys
import numpy as np, soundfile as sf
from scipy.signal import resample_poly, butter, sosfiltfilt, correlate
g, fg = sf.read(sys.argv[1], always_2d=True); x, fx = sf.read(sys.argv[2], always_2d=True)
als = gzip.open(sys.argv[3]).read().decode("utf8"); est = [binascii.unhexlify(re.sub(r"\s", "", b)) for b in re.findall(r"<ProcessorState>\s*([0-9A-Fa-f\s]+?)\s*</ProcessorState>", als)]
est = next(e for e in est if b"regionDesde" in e)
def doble(n): i = est.index(n) + len(n) + 1; k = est.index(b"\x04", i); return struct.unpack("<d", est[k + 1:k + 9])[0]
a, b = doble(b"regionDesde"), doble(b"regionHasta"); ia, ib = round(a * fx), round(b * fx)
v = x[ia:ib, :2]; vueltas = int(len(g) / fg / (b - a)) + 3
y = resample_poly(np.tile(v, (vueltas, 1)), fg // np.gcd(fg, fx), fx // np.gcd(fg, fx), axis=0)
sos = butter(6, 6000, fs=fg, output="sos"); G, Y = sosfiltfilt(sos, g, axis=0), sosfiltfilt(sos, y, axis=0)
n = fg; c = correlate(Y[: int((b - a) * fg) + 2 * n, 0], G[n:2 * n, 0], "valid", "fft"); d = int(np.argmax(c)) - n
L = (ib - ia) * fg / fx
if d < 0: d += round(L)
m = min(len(G), len(Y) - d); G, Y = G[:m], Y[d:d + m]
gan = [float(np.dot(G[:, k], Y[:, k]) / np.dot(Y[:, k], Y[:, k])) for k in (0, 1)]
# desfase por tramos de 0,1 s: si faltara o sobrara audio en un empalme, crecería
def fase(i, w=fg // 10):
    s, r = Y[i:i + w, 0], G[i:i + w, 0]; e = np.gradient(s); return -float(np.dot(r / gan[0] - s, e) / np.dot(e, e))
t = [fase(i) for i in range(n, m - n, fg // 10)]; r = G - Y * gan; bl = fg // 100
err = np.sqrt((r[: m // bl * bl].reshape(-1, bl, 2) ** 2).mean((1, 2))); sen = np.sqrt((G ** 2).mean())
costuras = [(k * L - d) / bl for k in range(1, vueltas + 1) if n < k * L - d < m - n]
ec = [err[int(k) - 1:int(k) + 2].max() for k in costuras]
print(f"región {a:.4f}-{b:.4f} s ({ib - ia} muestras) · grabados {len(g) / fg:.1f} s a {fg} Hz · {len(costuras)} empalmes")
print(f"ganancia L {20 * np.log10(gan[0]):+.3f} dB, R {20 * np.log10(gan[1]):+.3f} dB")
print(f"deriva entre el principio y el final: {(np.median(t[-20:]) - np.median(t[:20])) / fg * 1e6:+.2f} µs; desfase máximo entre tramos {np.ptp(t) / fg * 1e6:.1f} µs")
print(f"error {20 * np.log10(np.sqrt((r[n:m - n] ** 2).mean()) / sen):.1f} dB bajo la señal; en los empalmes, el peor {20 * np.log10(max(ec) / sen):.1f} dB; fuera, el peor {20 * np.log10(err[100:-100].max() / sen):.1f} dB")
