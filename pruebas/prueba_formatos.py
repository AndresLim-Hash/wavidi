"""Crea un archivo real de cada formato que admite la ventana, con nombres difíciles, y comprueba que el motor lo lee bien.

    python prueba_formatos.py audio.wav
"""
import re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
R = Path(__file__).parents[1]; sys.path.insert(0, str(R / "motor")); sys.stdout.reconfigure(encoding="utf-8")
from atm import base
FF = base._ffmpeg(); SIN_VENTANA = getattr(subprocess, "CREATE_NO_WINDOW", 0)
ventana = (R / "src/Editor.cpp").read_text(encoding="utf-8")
EXT = re.findall(r"\*\.(\w+)", ventana[ventana.index("const char* extensiones"):ventana.index("enum { tempoAuto")])
COMO = {"w64": ["-f", "w64"], "rf64": ["-f", "wav", "-rf64", "always"], "wave": ["-f", "wav"], "oga": ["-f", "ogg", "-c:a", "libvorbis"], "ogg": ["-c:a", "libvorbis"], "opus": ["-c:a", "libopus"],
        "aifc": ["-f", "aiff", "-c:a", "pcm_f32be"], "wma": ["-c:a", "wmav2"], "m4a": ["-c:a", "alac"], "mka": ["-c:a", "flac"]}
VIDEO = {"mp4": ["-c:v", "mpeg4", "-c:a", "aac"], "mov": ["-c:v", "mpeg4", "-c:a", "aac"], "mkv": ["-c:v", "mpeg4", "-c:a", "libmp3lame"], "webm": ["-c:v", "libvpx", "-c:a", "libopus"], "avi": ["-c:v", "mpeg4", "-c:a", "libmp3lame"]}
original = base.cargar_audio(sys.argv[1])[:, :44100 * 8]
# 23,976 no: la prueba es de sonido. Un vídeo mínimo basta.


def probar(ext: str, carpeta: Path):
    f = carpeta / f"canción ñ & 100% «prueba» [{ext}] 日本.{ext}"
    video = ["-f", "lavfi", "-i", "color=size=64x64:rate=10:duration=8"] if ext in VIDEO else []
    p = subprocess.run([FF, "-v", "error", "-y", "-f", "f32le", "-ar", "44100", "-ac", "2", "-i", "-", *video, *(VIDEO.get(ext) or COMO.get(ext, [])), "-ar", "48000", str(f)],
                       input=original.T.tobytes(), capture_output=True, creationflags=SIN_VENTANA)
    if p.returncode: return ext, False, "no se ha podido crear: " + p.stderr.decode("utf-8", "replace")[:200]
    x = base.cargar_audio(f); n = min(x.shape[1], original.shape[1]); a, b = original.mean(0)[:n], x.mean(0)[:n]
    c = np.fft.irfft(np.fft.rfft(a, 2 * n).conj() * np.fft.rfft(b, 2 * n)); k = int(np.argmax(c)); k = k - 2 * n if k > n else k
    b2 = np.roll(b, -k); parecido = float(np.corrcoef(a[5000:-5000], b2[5000:-5000])[0, 1])
    return ext, parecido > 0.97 and abs(k) < 441 * 6, f"parecido {parecido:.4f}, desfase {k / 44.1:+.1f} ms, duración {x.shape[1] / 44100:.2f} s"


with tempfile.TemporaryDirectory() as t:
    t = Path(t)
    with ThreadPoolExecutor(4) as p: r = list(p.map(lambda e: probar(e, t), EXT))
    for ext, bien, texto in r: print("OK  " if bien else "MAL ", ext.ljust(5), texto)
    mal = sum(not x[1] for x in r)
    # Un vídeo sin sonido tiene que explicarse.
    subprocess.run([FF, "-v", "error", "-y", "-f", "lavfi", "-i", "color=size=64x64:rate=10:duration=1", "-c:v", "mpeg4", str(t / "mudo.mp4")], creationflags=SIN_VENTANA)
    (t / "roto.wav").write_bytes(b"esto no es un audio" * 50); (t / "vacio.wav").write_bytes(b"")
    for f, debe in (("mudo.mp4", "no tiene sonido"), ("roto.wav", "No se pudo leer"), ("vacio.wav", "No se pudo leer")):
        try: base.cargar_audio(t / f); e = "lo ha leído"
        except Exception as x: e = str(x)
        bien = debe in e and "\n" not in e; mal += not bien; print("OK  " if bien else "MAL ", f, "->", e[:160])
print(len(EXT), "formatos;", mal, "fallos"); sys.exit(1 if mal else 0)
