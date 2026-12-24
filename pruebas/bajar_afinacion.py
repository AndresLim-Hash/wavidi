"""Baja unas tomas de VocalSet (CC BY 4.0) con y sin vibrato, para comprobar que se distinguen.

Ocupa 2 GB: se lee el índice del zip por internet y solo se piden las tomas elegidas."""
import io, random, struct, sys, time, urllib.request, zipfile, zlib
from pathlib import Path
D = Path(__file__).resolve().parents[1] / "datos/afinacion"
Z = "https://zenodo.org/api/records/"


def pedir(url, a=None, b=None):
    r = urllib.request.Request(url, headers={"User-Agent": "python-urllib", **({"Range": f"bytes={a}-{b}"} if a is not None else {})})
    for k in range(6):
        try: return urllib.request.urlopen(r, timeout=60)
        except urllib.error.HTTPError as e:
            if e.code != 429 or k == 5: raise
            time.sleep(int(e.headers.get("Retry-After") or 0) or 30)


class Remoto(io.RawIOBase):
    """Un archivo de internet que se lee a trozos."""
    def __init__(self, url, largo): self.url, self.largo, self.p = url, largo, 0
    def seekable(self): return True
    def readable(self): return True
    def tell(self): return self.p
    def seek(self, d, de=0): self.p = {0: 0, 1: self.p, 2: self.largo}[de] + d; return self.p
    def readinto(self, b):
        n = min(len(b), self.largo - self.p)
        if n <= 0: return 0
        x = pedir(self.url, self.p, self.p + n - 1).read(); b[:len(x)] = x; self.p += len(x); return len(x)


def vocalset(por_clase=40):
    url, largo = Z + "1442513/files/VocalSet11.zip/content", None
    with pedir(url, 0, 0) as r: largo = int(r.headers["Content-Range"].split("/")[1])
    with zipfile.ZipFile(io.BufferedReader(Remoto(url, largo), 1 << 21)) as z: indice = z.infolist()
    todos = [i for i in indice if i.filename.lower().endswith(".wav") and "__MACOSX" not in i.filename and "/._" not in i.filename]
    if "-v" in sys.argv: print(len(todos), *sorted({"/".join(i.filename.split("/")[-3:-1]) for i in todos}), sep="\n  ")
    azar = random.Random(5)
    for clase in ("vibrato", "straight"):
        c = sorted((i for i in todos if f"/{clase}/" in i.filename), key=lambda i: i.filename); azar.shuffle(c)
        for i in c[:por_clase]:
            f = D / "vocalset" / clase / Path(i.filename).name
            if f.exists(): continue
            time.sleep(1.5)   # Zenodo admite unas 60 peticiones por minuto
            x = pedir(url, i.header_offset, i.header_offset + 30 + len(i.filename.encode()) + 400 + i.compress_size).read()
            n, m = struct.unpack("<HH", x[26:30]); x = x[30 + n + m:][:i.compress_size]
            x = zlib.decompress(x, -15) if i.compress_type == 8 else x
            assert zlib.crc32(x) == i.CRC, i.filename
            f.parent.mkdir(parents=True, exist_ok=True); f.write_bytes(x)


if __name__ == "__main__":
    vocalset()
    print(sum(1 for _ in (D / "vocalset").rglob("*.wav")), "tomas")
