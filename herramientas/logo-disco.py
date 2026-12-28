"""Exporta los SVG de docs/logo-disco a PNG e ICO. Uso: python logo-disco.py
Necesita Pillow, playwright y Chrome. No toca los iconos de la app."""
import io, os, struct
from PIL import Image
from playwright.sync_api import sync_playwright

d = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'docs', 'logo-disco')
R = {}
with sync_playwright() as p:
    b = p.chromium.launch(channel='chrome')
    g = b.new_page(viewport={'width': 1024, 'height': 1024})
    for n in ('logo', 'logo-cuadrado', 'logo-chico', 'logo-texto', 'logo-texto-transparente'):
        svg = open(f'{d}/{n}.svg', encoding='utf8').read()
        g.set_content('<style>body{margin:0}svg{display:block}</style>' + svg)
        R[n] = Image.open(io.BytesIO(g.screenshot(omit_background=True))).convert('RGBA')
    b.close()

def de(n):
    return R['logo-chico' if n <= 32 else 'logo'].resize((n, n), Image.LANCZOS)

R['logo'].save(f'{d}/logo.png', optimize=True)
R['logo-cuadrado'].convert('RGB').save(f'{d}/logo-cuadrado.png', optimize=True)
R['logo-texto'].convert('RGB').save(f'{d}/logo-texto.png', optimize=True)
R['logo-texto-transparente'].save(f'{d}/logo-texto-transparente.png', optimize=True)
for n in (16, 22, 32, 48, 256, 512):
    de(n).save(f'{d}/icono_{n}px.png', optimize=True)

tam, datos = (16, 24, 32, 48, 64, 128, 256), []
for n in tam:
    b = io.BytesIO(); de(n).save(b, 'PNG'); datos.append(b.getvalue())
pos = 6 + 16 * len(tam)
ico = struct.pack('<HHH', 0, 1, len(tam))
for n, b in zip(tam, datos):
    ico += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(b), pos)
    pos += len(b)
open(f'{d}/OpenLogic.ico', 'wb').write(ico + b''.join(datos))
