"""Construye los dos manuales en PDF:  python docs/manual/construir.py [--revisar]

Fuentes: guia_rapida.html, guia_completa.html, estilo.css y capturas/ (AtmTests flujo <carpeta> capturas <conversiones>, y se copian aquí).
Las marcas numeradas (<!--MARCAS id:n ...-->) se colocan solas sobre su control, con capturas/controles.json.
Necesita Google Chrome, PyMuPDF y Pillow. Mismo método que los de BeatShuffler y Reanima.
Los PDF van dentro del plugin (Contents/Resources): el menú ? los abre."""
import html, json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import pymupdf

AQUI = Path(__file__).resolve().parent
CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"
VERSION = re.search(r"project\(AudioToMidi VERSION ([\d.]+)", (AQUI / "../../CMakeLists.txt").read_text(encoding="utf-8")).group(1)
W, H, MM = 1200, 780, 72 / 25.4
MAPA = json.loads((AQUI / "capturas/controles.json").read_text(encoding="utf-8"))
# Lo que la ventana dibuja sin ser un control: src/Editor.cpp y src/ui/Vistas.h.
MAPA |= {"archivo": [224, 10, 484, 34], "ayuda": [1160, 14, 28, 26], "pista": [12, 237, 214, 62], "mapa": [226, 98, 956, 22], "onda": [226, 146, 956, 88]}
DOCS = {"guia_rapida.html": "Guía rápida", "guia_completa.html": "Guía completa"}
PDF = {"guia_rapida.html": "WAVIDI-Guia-rapida.pdf", "guia_completa.html": "WAVIDI-Guia-completa.pdf"}


def marcas(m):
    """id:n pone la marca en la esquina del control. Para no taparlo: id:n:i a su izquierda, id:n:b debajo, id:n:x,y a esa distancia de su esquina."""
    s = '<div class="lienzo">' + m.group(1)
    for par in m.group(2).split():
        ident, n, sitio = (par + "::").split(":")[:3]
        x, y, w, h = MAPA[ident]
        dx, dy = {"": (2, 2), "i": (-12, h / 2), "b": (w / 2, h + 12)}.get(sitio) or map(float, sitio.split(","))
        cx, cy = x + dx, y + dy
        s += f'<span class="marca" style="left:{cx / W * 100:.2f}%;top:{cy / H * 100:.2f}%">{n}</span>'
    return s + "</div>"


def imprimir(fuente, pdf):
    perfil = pdf.with_suffix(".perfil")
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", f"--user-data-dir={perfil}", "--no-first-run", "--no-pdf-header-footer",
                    "--virtual-time-budget=4000", f"--print-to-pdf={pdf}", fuente.as_uri()], check=True, capture_output=True, timeout=90)


def construir(nombre, tmp):
    titulo = DOCS[nombre]
    t = (AQUI / nombre).read_text(encoding="utf-8")
    t = t.replace("<!--VERSION-->", VERSION)
    t = re.sub(r'(<img[^>]*>)\s*<!--MARCAS ([^>]*?)-->', marcas, t)
    caps = [(i, n, html.unescape(x)) for i, n, x in re.findall(r'<h2 class="cap(?: sigue)?" id="([^"]+)"><span class="n">(\d+)</span>(.*?)</h2>', t)]
    fuente = AQUI / f"_{nombre}"
    def indice(pag):
        return "\n".join(f'<li class="cap"><a href="#{i}"><span class="t">{n}  {html.escape(x)}</span><span class="puntos"></span><span class="pg">{pag.get(i, "00")}</span></a></li>' for i, n, x in caps)
    try:
        pag = {}
        for vuelta in (1, 2):
            fuente.write_text(t.replace("<!--INDICE-->", indice(pag)), encoding="utf-8")
            pdf = tmp / f"{Path(nombre).stem}_{vuelta}.pdf"
            imprimir(fuente, pdf)
            doc = pymupdf.open(pdf)
            enlaces = sorted((l["from"].y0, l["page"] + 1) for l in doc[1].get_links() if l.get("page", -1) >= 0)
            assert len(enlaces) == len(caps), f"{nombre}: {len(enlaces)} enlaces para {len(caps)} capítulos"
            nuevo = {c[0]: e[1] for c, e in zip(caps, enlaces)}
            assert vuelta == 1 or nuevo == pag, "el índice no cuadra"
            pag = nuevo
    finally:
        fuente.unlink(missing_ok=True)
    f = pymupdf.Font(fontfile=r"C:\Windows\Fonts\segoeui.ttf")
    for p in doc.pages(1):
        p.wrap_contents()
        cap = next((f"{n}  {x}" for i, n, x in reversed(caps) if pag[i] <= p.number + 1), "")
        y, d = 13.5 * MM, p.rect.width - 17 * MM
        w = pymupdf.TextWriter(p.rect)
        w.append((17 * MM, y), f"WAVIDI · {titulo.upper()}", font=f, fontsize=6.6)
        if cap: w.append((d - f.text_length(cap, 7.2), y), cap, font=f, fontsize=7.2)
        w.write_text(p, color=(.36, .39, .46))
        p.draw_line((17 * MM, y + 4), (d, y + 4), color=(.87, .89, .92), width=.5)
        assert len(p.get_text().strip()) > 200, f"{nombre}: página {p.number + 1} casi vacía"
    doc.set_toc([[1, f"{n}. {x}", pag[i]] for i, n, x in caps])
    doc.set_metadata({"title": f"WAVIDI — {titulo}", "author": "Blackpanda"})
    doc.subset_fonts()
    doc.save(AQUI / PDF[nombre], garbage=3, deflate=True)
    if "--revisar" in sys.argv:
        for p in doc: p.get_pixmap(dpi=60).save(tmp / f"{Path(nombre).stem}_{p.number + 1:02d}.png")
    return f"{titulo}: {doc.page_count} páginas"


if __name__ == "__main__":
    import tempfile
    tmp = Path(sys.argv[sys.argv.index("--revisar") + 1]) if "--revisar" in sys.argv else Path(tempfile.mkdtemp())
    tmp.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor() as ex:
        for r in ex.map(lambda n: construir(n, tmp), DOCS): print(r)
