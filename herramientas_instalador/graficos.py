"""Icono y graficos del instalador:  python herramientas_instalador/graficos.py
La marca de WAVIDI: una onda que se convierte en notas. Fondo de la familia. Mismo metodo que el de BeatShuffler."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

INST = Path(__file__).resolve().parent
BG, PANEL, EDGE, TXT, DIM = (12, 14, 18), (28, 32, 41), (43, 49, 61), (230, 234, 241), (139, 148, 166)
AZUL, NARANJA, VERDE, VIOLETA = (63, 200, 255), (255, 154, 60), (123, 224, 138), (183, 155, 255)
NEGRITA = r"C:\Windows\Fonts\segoeuib.ttf"


def fondo(w, h):
    im = Image.new("RGB", (1, h))
    for y in range(h):
        t = y / max(1, h - 1)
        im.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(PANEL, BG)))
    return im.resize((w, h)).convert("RGBA")


def simbolo(n):
    """A la izquierda, el audio; a la derecha, sus notas en un piano roll."""
    im = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    a = n * 0.044
    for i, alto in enumerate((0.16, 0.34, 0.52, 0.30)):
        x, h = n * (0.175 + 0.076 * i), n * alto / 2
        d.rounded_rectangle([x, n / 2 - h, x + a, n / 2 + h], radius=a / 2, fill=AZUL + (255,))
    for x, y, largo, color in ((0.50, 0.60, 0.15, NARANJA), (0.58, 0.46, 0.17, VERDE), (0.68, 0.32, 0.15, VIOLETA)):
        d.rounded_rectangle([n * x, n * y, n * (x + largo), n * (y + 0.088)], radius=n * 0.022, fill=color + (255,))
    return im


def icono(n):
    g = 1024
    im = fondo(g, g)
    s = simbolo(g)
    s = s.resize((round(g * 1.12),) * 2, Image.LANCZOS).crop((round(g * .06), round(g * .06), round(g * .06) + g, round(g * .06) + g))
    im.alpha_composite(Image.blend(Image.new("RGBA", (g, g)), s.filter(ImageFilter.GaussianBlur(g * 0.02)), 0.5))
    im.alpha_composite(s)
    ImageDraw.Draw(im).rounded_rectangle([4, 4, g - 5, g - 5], radius=g * 0.18, outline=EDGE + (255,), width=12)
    m = Image.new("L", (g, g), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, g - 1, g - 1], radius=g * 0.18, fill=255)
    im.putalpha(m)
    return im.resize((n, n), Image.LANCZOS)


def lateral(e):
    w, h = 164 * 4, 314 * 4
    im = fondo(w, h)
    im.alpha_composite(simbolo(w), (0, round(h * 0.10)))
    d = ImageDraw.Draw(im)
    # WAVIDI con las dos ies como notas, igual que en la ventana (Theme::marca)
    px = 118
    f, u = ImageFont.truetype(NEGRITA, px), px / 20
    def escribir(d, x, base, pinta):
        for c in ("W", "A", "V", 4.6, "D", 0.0):
            if isinstance(c, str):
                if pinta: d.text((x, base), c, font=f, fill=TXT, anchor="ls")
                x += d.textlength(c, font=f) + (1.4 if c in "WA" else 3.0) * u * 0.72
            else:
                if pinta: d.rounded_rectangle([x + .4 * u, base - (14 + c) * u, x + 4.6 * u, base - c * u], radius=1.3 * u, fill=AZUL)
                x += 7.4 * u
        return x
    escribir(d, (w - escribir(d, 0, 0, False)) / 2 + 1.5 * u, h * 0.645, True)
    f2 = ImageFont.truetype(NEGRITA, 36)
    b = "B L A C K P A N D A"
    d.text(((w - d.textlength(b, font=f2)) / 2, h * 0.69), b, font=f2, fill=DIM)
    for i, color in enumerate((AZUL, VERDE, NARANJA, VIOLETA)):
        d.rectangle([i * w / 4, h - 14, (i + 1) * w / 4, h], fill=color)
    return im.resize((round(164 * e), round(314 * e)), Image.LANCZOS).convert("RGB")


INST.mkdir(exist_ok=True)
tam = [16, 20, 24, 32, 40, 48, 64, 128, 256]
caps = [icono(n) for n in tam]
caps[-1].save(INST / "wavidi.ico", sizes=[(n, n) for n in tam], append_images=caps[:-1])
for p in (100, 125, 150, 175, 200):
    lateral(p / 100).save(INST / f"lateral_{p}.bmp")
    m = Image.new("RGBA", (round(.55 * p),) * 2, BG + (255,)); m.alpha_composite(icono(m.width)); m.convert("RGB").save(INST / f"mini_{p}.bmp")
