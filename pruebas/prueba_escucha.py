"""La onda y la escucha salen de escucha.wav: tiene que ser el audio original, en su sitio y a su nivel."""
import subprocess, sys, tempfile
from pathlib import Path
import numpy as np, soundfile as sf
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8")
from atm import base
import convertir; from convertir import escribir_escucha
sys.stdout = convertir._protocolo  # el motor se queda con la salida normal
D = Path(tempfile.mkdtemp()); g = np.random.default_rng(3); mal = 0
def tono(sr, canales, dur=4.0):  # acordes distintos en cada lado, por debajo de 7 kHz, con entradas bruscas
    t = np.arange(int(sr * dur)) / sr; x = np.zeros((len(t), canales))
    for c in range(canales):
        for k in range(12):
            a = g.uniform(0, dur - .5); x[:, c] += .09 * np.sin(2 * np.pi * g.uniform(80, 6500) * (t - a)) * ((t >= a) & (t < a + .5))
    return x * .9 / np.abs(x).max()
for sr, canales, sub, ext in [(44100, 2, "PCM_16", "wav"), (44100, 1, "PCM_16", "wav"), (16000, 1, "PCM_16", "wav"), (48000, 2, "PCM_24", "wav"), (48000, 1, "FLOAT", "wav"),
                              (96000, 2, "PCM_24", "flac"), (44100, 1, "PCM_16", "flac"), (44100, 1, None, "m4a"), (48000, 2, None, "m4a"), (44100, 1, None, "mp3")]:
    x = tono(sr, canales); f = D / f"{sr}_{canales}_{sub}.{ext}"
    if sub: sf.write(f, x, sr, subtype=sub)
    else:
        sf.write(D / "t.wav", x, sr, subtype="FLOAT"); subprocess.run([base._ffmpeg(), "-v", "error", "-y", "-i", str(D / "t.wav"), "-b:a", "256k", str(f)], check=True)
    mono = base.es_mono(f); audio = base.cargar_audio(f); y = D / "y.wav"
    escribir_escucha(y, audio * 2 ** .5 if mono else audio, 44100, []); z, _ = sf.read(y, always_2d=True)
    peor_g = peor_t = 0
    for c in (0, 1):  # ganancia y retraso medidos en el espectro, frente al original
        a = x[:, min(c, canales - 1)]; n = int(min(len(a) / sr, len(z) / 44100) * 100) / 100
        A, B = np.fft.rfft(a[:int(round(n * sr))]) / (n * sr), np.fft.rfft(z[:int(round(n * 44100)), c]) / (n * 44100)
        k = slice(int(80 * n), int(6500 * n)); X = A[k].conj() * B[k]; w = np.arange(k.start, k.stop) / n
        peor_g = max(peor_g, abs(20 * np.log10(abs(X.sum()) / (abs(A[k]) ** 2).sum())))
        m = abs(A[k]) > .05 * abs(A[k]).max(); peor_t = max(peor_t, abs((np.angle(X[m]) * abs(X[m]) * w[m]).sum() / (abs(X[m]) * w[m] ** 2).sum() / (2 * np.pi)))
    # Contra lo que hay en el archivo. En estéreo, idéntico; en mono, dos redondeos a 16 bits: en FFmpeg (0,5 × 1,414) y al escribir la escucha (1).
    pasos = np.abs(np.repeat(sf.read(f, always_2d=True)[0], 2, 1)[:, [0, -1]] - z[:, :2]).max() * 32768 if sr == 44100 and sub == "PCM_16" else None
    igual = pasos is not None and pasos <= (1.71 if canales == 1 else 0)
    bien = mono == (canales == 1) and peor_g < .1 and peor_t < 1 / 44100 and (igual or sr != 44100 or sub != "PCM_16"); mal += not bien
    print("OK  " if bien else "MAL ", f"{ext:4s} {sr} Hz {'mono' if canales == 1 else 'estéreo':8s} nivel a {peor_g:.3f} dB, posición a {peor_t * 1e6:.1f} µs", f"· muestra a muestra, a {pasos:.2f} pasos de 16 bits" if pasos is not None else "")
print("prueba_escucha:", "correcto" if not mal else f"{mal} fallos"); sys.exit(bool(mal))
