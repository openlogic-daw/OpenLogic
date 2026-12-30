"""Dibuja el logo de OpenLogic y lo pone en todos los sitios donde sale.
Uso: python logo.py    Necesita Pillow y Segoe UI (Windows)."""
import io, math, os, struct
from PIL import Image, ImageDraw, ImageFont

raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def ruta(*p):
    return os.path.join(raiz, *p)

# Medidas en un lienzo de 1024: radio del centro de cada aro y su grosor
AROS = [(387, 26), (318, 14), (249, 14), (137.5, 26)]
RADIOS = [-90, -30, 45, 135, 210]
# Por debajo de 48 px, menos líneas y más gruesas
CHICO = [(372, 62), (150, 56)]

def logo(n, fondo='redondo'):
    """fondo: redondo, cuadrado o nada (solo la marca)"""
    k = max(1, math.ceil(4096 / n)) if n < 1024 else 4
    lado = n * k
    s = lado / 1024
    im = Image.new('RGBA', (lado, lado), (0, 0, 0, 255) if fondo == 'cuadrado' else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if fondo == 'redondo':
        d.rounded_rectangle((0, 0, lado - 1, lado - 1), 230 * s, fill=(0, 0, 0, 255))
    c, blanco = lado / 2, (255, 255, 255, 255)
    chico = n < 48
    aros, ancho = (CHICO, 40) if chico else (AROS, 14)
    for a in RADIOS:
        x, y = math.cos(math.radians(a)), math.sin(math.radians(a))
        r0, r1 = aros[-1][0], aros[0][0]
        w = ancho / 2
        d.polygon([(c + (x * r + y * t) * s, c + (y * r - x * t) * s) for r, t in ((r0, w), (r1, w), (r1, -w), (r0, -w))], fill=blanco)
    for r, g in aros:
        e = (r + g / 2) * s
        d.ellipse((c - e, c - e, c + e, c + e), outline=blanco, width=round(g * s))
    e = (56 if chico else 39) * s
    d.ellipse((c - e, c - e, c + e, c + e), fill=blanco)
    return im.resize((n, n), Image.LANCZOS)

def ico(f):
    tam, datos = (16, 24, 32, 48, 64, 128, 256), []
    for n in tam:
        b = io.BytesIO(); logo(n).save(b, 'PNG'); datos.append(b.getvalue())
    pos = 6 + 16 * len(tam)
    r = struct.pack('<HHH', 0, 1, len(tam))
    for n, b in zip(tam, datos):
        r += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(b), pos)
        pos += len(b)
    open(f, 'wb').write(r + b''.join(datos))

def cartel(w, h, x, y, n, tx, px, fondo):
    """el icono y, a su derecha, el nombre"""
    im = Image.new('RGB', (w, h), fondo)
    m = logo(n)
    im.paste(m, (x, y), m)
    ImageDraw.Draw(im).text((tx, y + n / 2), 'OpenLogic', (232, 232, 232), ImageFont.truetype('segoeuil.ttf', px), anchor='lm')
    return im

if __name__ == '__main__':
    rec = ruta('ardour', 'gtk2_ardour', 'resources')
    for n in (16, 22, 32, 48, 256, 512):
        logo(n).save(os.path.join(rec, f'OpenLogic-icon_{n}px.png'), optimize=True)
    cartel(400, 348, 36, 117, 114, 174, 46, (24, 24, 24)).save(os.path.join(rec, 'OpenLogic-splash.png'), optimize=True)
    cartel(100, 87, 7, 27, 32, 43, 12, (24, 24, 24)).save(os.path.join(rec, 'OpenLogic-small-splash.png'), optimize=True)
    ico(ruta('ardour', 'gtk2_ardour', 'icons', 'OpenLogic.ico'))
    logo(1024).save(ruta('docs', 'logo.png'), optimize=True)
    logo(256).save(ruta('docs', 'logo-github.png'), optimize=True)
    logo(1024, 'cuadrado').convert('RGB').save(ruta('docs', 'readme', 'logo.png'), optimize=True)
    logo(180).save(ruta('web', 'img', 'icono.png'), optimize=True)
    # El asistente de instalación: la franja de la izquierda y el icono de arriba, para 100, 150 y 200 %
    for p in (100, 150, 200):
        w, h = 164 * p // 100, 314 * p // 100
        im = Image.new('RGB', (w, h), (0, 0, 0))
        m = logo(w * 3 // 4, 'nada')
        im.paste(m, ((w - m.width) // 2, h // 2 - m.height * 2 // 3), m)
        ImageDraw.Draw(im).text((w / 2, h * .70), 'OpenLogic', (255, 255, 255), ImageFont.truetype('segoeui.ttf', 19 * p // 100), anchor='mm')
        im.save(ruta('herramientas', 'instalador', f'franja-{p}.bmp'))
        n = 55 * p // 100
        im = Image.new('RGB', (n, n), (255, 255, 255))
        m = logo(n)
        im.paste(m, (0, 0), m)
        im.save(ruta('herramientas', 'instalador', f'icono-{p}.bmp'))
