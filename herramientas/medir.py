"""Mide colores (mediana de un parche) y bordes en las capturas de referencia."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
R = Path(__file__).resolve().parent.parent / "referencias" / "logic13"
_c = {}
def img(n):
    if n not in _c:
        _c[n] = np.asarray(Image.open(next(R.glob(f"{n}.*"))).convert("RGB")).astype(int)
    return _c[n]
def color(n, x, y, r=2):
    p = img(n)[y-r:y+r+1, x-r:x+r+1].reshape(-1, 3)
    return "#%02x%02x%02x" % tuple(np.median(p, 0).astype(int))
def bordes(n, eje, fijo, a, b, u=10):
    """Posiciones donde cambia el color a lo largo de una linea."""
    I = img(n); L = I[fijo, a:b] if eje == "x" else I[a:b, fijo]
    d = np.abs(np.diff(L, axis=0)).sum(1); out = []
    for i in np.where(d > u)[0]:
        if not out or a+i-out[-1] > 2: out.append(int(a+i))
    return out
P = [
 # nombre, captura, x, y
 ("barra superior",2,340,100),("grupo de botones",2,58,64),("boton activo grupo",2,70,69),
 ("LCD fondo",2,760,82),("ciclo boton",2,566,80),("grabar",2,538,80),("play activo",12,622,80),
 ("metronomo activo",2,1550,72),("inspector fondo",2,110,460),("inspector caja",2,110,190),
 ("menu pistas fondo",2,860,137),("cabecera pista",2,470,400),("cabecera seleccionada",2,470,740),
 ("rejilla fondo",2,1850,690),("area vacia",2,1000,1035),("pista global oscura",2,900,220),
 ("regla ciclo",2,1450,166),("regla normal",12,700,166),("azul activo",2,1200,130),("naranja H",2,340,170),
 ("solo activo",8,383,170),("M mudo",12,341,300),("R armada",4,904,637),
 ("insert azul",2,146,609),("instrumento verde",1,27,571),("read verde fondo",8,28,748),("slot vacio",2,146,498),
 ("region cian",2,800,374),("region cian selec cuerpo",2,1500,790),("region cian selec titulo",2,1700,757),
 ("region ambar",2,850,447),("region morada",2,900,550),("region azul",2,900,640),("region muda",2,1700,407),
 ("region violeta",9,1200,265),("region naranja",9,1100,365),("region magenta",9,1100,520),("region roja",9,1000,828),
 ("region selec titulo ambar",10,1000,700),("fila sub-pila violeta",10,800,300),("fila sub-pila marron",10,700,700),
 ("paso activo",8,680,855),("paso inactivo",8,600,880),("paso naranja",8,590,1030),
 ("explorador fondo",3,400,140),("explorador lista par",3,400,334),("explorador lista impar",3,400,358),("borde foco",2,1000,118),
 ("medidor verde",7,602,960),("menu contextual",17,1200,590),("menu seleccion",1,1800,422),("panel flotante",1,820,300),
 ("session player amarillo",12,1150,805),
 ("mixer fondo",19,570,700),("mixer canal selec",19,1495,840),("mixer filtro activo",19,1135,640),
]
if __name__ == "__main__":
    for t in P: print(f"{t[0]:28}{color(*t[1:])}  [{t[1]} @ {t[2]},{t[3]}]")
    print("\nbordes")
    print("ventana x (cap 2, y=460)", bordes(2,"x",460,0,760))
    print("ventana y (cap 2, x=236..)", bordes(2,"y",330,28,360))
    print("ventana y (cap 8, x=1000)", bordes(8,"y",1000,560,1079))
    print("filas pista (cap 2, x=245)", bordes(2,"y",245,340,1020))
    print("filas pista (cap 10, x=240)", bordes(10,"y",240,190,1079))
    print("filas pista (cap 6, x=768)", bordes(6,"y",768,340,800))
    print("cap3 y=460 x", bordes(3,"x",460,500,1260))
    print("cap2 cabecera y=400 x", bordes(2,"x",382,236,740))
    print("grupos barra y=80 x", bordes(2,"x",68,0,1919))
    print("mixer x (cap19 y=925)", bordes(19,"x",940,440,1562))
    print("mixer y (cap19 x=570)", bordes(19,"y",571,625,950))
