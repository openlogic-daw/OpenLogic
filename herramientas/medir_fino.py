"""Mide el vidrio de los menus comparando la misma escena con y sin menu.

Modelo por canal:  menu = a*(L + s*(F - L)) + b
F = fondo desenfocado (sigma), L = su luminancia, a = transparencia, s = saturacion, b = tinte sumado.
El texto se descarta por ser lo que no encaja. Uso: medir_fino.py CASO [carpeta]
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
R = Path(__file__).resolve().parent.parent / "referencias" / "logic13"
# con, sin, caja, signo del texto (+1 claro, -1 oscuro)
CASOS = {"herramientas": (82, 81, (1244,114,1392,418), 1),
         "efectos": (63, 62, (402,606,562,1020), 1),
         "claro": (65, 66, (94,100,266,440), -1)}
def img(n): return np.asarray(Image.open(next(R.glob(f"{n}-*"))).convert("RGB")).astype(float)
def hexa(c): return "#%02x%02x%02x" % tuple(int(round(min(255, max(0, v)))) for v in c)
W = np.array([.2126, .7152, .0722])

def ajustar(caso, salida=None):
    con, sin, (x0,y0,x1,y1), signo = CASOS[caso]
    p = 60; X0, Y0 = max(0,x0-p), max(0,y0-p)
    B = img(sin)[Y0:y1+p, X0:x1+p]; Y = img(con)[y0:y1, x0:x1]; h, w = Y.shape[:2]; res = []
    for s in (4, 5, 6, 7, 8, 9, 10, 12, 14, 17):
        F = np.stack([gaussian_filter(B[..., k], s, mode="nearest") for k in range(3)], -1)[y0-Y0:y0-Y0+h, x0-X0:x0-X0+w]
        L = np.repeat((F @ W)[..., None], 3, -1)
        G = np.stack([L, F-L, np.ones_like(F)], -1); ok = np.ones((h, w), bool)
        for _ in range(12):
            t = np.linalg.lstsq(G[ok].reshape(-1, 3), Y[ok].ravel(), rcond=None)[0]
            r = Y - G @ t; u = max(3, 2.2*np.median(np.abs(r[ok])))
            ok = (r.mean(-1)*signo < u) & (np.abs(r).max(-1) < 4*u)
        res.append((np.abs(r[ok]).mean()/ok.mean(), s, t, ok.mean(), G @ t, np.abs(r[ok]).mean()))
    for e, s, t, o, _, m in res: print(f"  {caso} sigma {s:>2} error {m:.2f} usados {o:.2f} a {t[0]:.2f} sat {t[1]/t[0]:.2f} b {t[2]:.0f}")
    e, s, t, o, S, m = min(res, key=lambda q: q[0])
    print(f"{caso}: sigma {s}, transparencia {t[0]:.2f}, saturacion {t[1]/t[0]:.2f}, suma {t[2]:.0f} -> sobre #1a1a1a {hexa([26*t[0]+t[2]]*3)}")
    if salida: Image.fromarray(np.hstack([Y, np.full((h,6,3),255.), S]).clip(0,255).astype("uint8")).save(f"{salida}/vidrio-{caso}.png")
if __name__ == "__main__": ajustar(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
