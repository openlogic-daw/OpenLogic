"""Pone .local/icono.png en la carpeta del programa ya reunido, si existe.
Uso: python icono.py <carpeta de OpenLogic>
Es solo para esta copia: la carpeta .local no va en git, y con
«compilar.ps1 -Publico» no se usa."""
import ctypes, io, os, struct, sys
from ctypes import wintypes

aqui = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
origen = os.path.join(aqui, '.local', 'icono.png')
salida = os.path.abspath(sys.argv[1])
if os.environ.get('OPENLOGIC_PUBLICO') or not os.path.exists(origen):
    sys.exit(0)
try:
    from PIL import Image
except ImportError:
    print('AVISO: falta Pillow; se queda el icono del repositorio')
    sys.exit(0)

im = Image.open(origen).convert('RGBA')
# sin la sombra ni el margen: solo lo que es casi opaco
caja = im.getchannel('A').point(lambda a: 255 if a > 200 else 0).getbbox()
im = im.crop(caja)
def de(n):
    return im.resize((n, n), Image.LANCZOS)

rec = os.path.join(salida, 'share', 'ardour9', 'resources')
for n in (16, 22, 32, 48, 256, 512):
    de(n).save(os.path.join(rec, f'OpenLogic-icon_{n}px.png'))
for nombre, x, y, n in (('splash', 36, 117, 114), ('small-splash', 7, 27, 32)):
    f = os.path.join(rec, f'OpenLogic-{nombre}.png')
    s = Image.open(os.path.join(aqui, 'ardour', 'gtk2_ardour', 'resources', f'OpenLogic-{nombre}.png')).convert('RGB')
    s.paste(s.getpixel((2, 2)), (x - 1, y - 1, x + n + 1, y + n + 1))
    s.paste(de(n), (x, y), de(n))
    s.save(f)

# El icono del .exe: se cambian sus recursos
k = ctypes.WinDLL('kernel32', use_last_error=True)
k.BeginUpdateResourceW.restype = wintypes.HANDLE
k.BeginUpdateResourceW.argtypes = [wintypes.LPCWSTR, wintypes.BOOL]
k.UpdateResourceW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, wintypes.WORD, ctypes.c_char_p, wintypes.DWORD]
k.EndUpdateResourceW.argtypes = [wintypes.HANDLE, wintypes.BOOL]
k.LoadLibraryExW.restype = wintypes.HMODULE
k.LoadLibraryExW.argtypes = [wintypes.LPCWSTR, wintypes.HANDLE, wintypes.DWORD]
k.FreeLibrary.argtypes = [wintypes.HMODULE]
RT_ICON, RT_GROUP = 3, 14
exe = os.path.join(salida, 'bin', 'OpenLogic.exe')

grupos = []
QUE = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p, wintypes.WORD, ctypes.c_void_p)
def uno(m, tipo, nombre, idioma, _):
    grupos.append((nombre if nombre < 65536 else ctypes.wstring_at(nombre), idioma))
    return True
NOM = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
f_idioma = QUE(uno)
def cada(m, tipo, nombre, _):
    k.EnumResourceLanguagesW(m, ctypes.c_void_p(tipo), ctypes.c_void_p(nombre), f_idioma, None)
    return True
k.EnumResourceLanguagesW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, ctypes.c_void_p, QUE, ctypes.c_void_p]
k.EnumResourceNamesW.argtypes = [wintypes.HMODULE, ctypes.c_void_p, NOM, ctypes.c_void_p]
m = k.LoadLibraryExW(exe, None, 2)
if not m:
    sys.exit('No se pudo leer el icono del programa')
k.EnumResourceNamesW(m, ctypes.c_void_p(RT_GROUP), NOM(cada), None)
k.FreeLibrary(m)
if not grupos:
    sys.exit('El programa no tiene icono que cambiar')

tam = (16, 24, 32, 48, 64, 128, 256)
datos, tabla = [], struct.pack('<HHH', 0, 1, len(tam))
for i, n in enumerate(tam):
    b = io.BytesIO(); de(n).save(b, 'PNG'); b = b.getvalue()
    datos.append(b)
    tabla += struct.pack('<BBBBHHIH', n % 256, n % 256, 0, 0, 1, 32, len(b), i + 1)
h = k.BeginUpdateResourceW(exe, False)
bien = bool(h)
for nombre, idioma in grupos:
    p = ctypes.c_void_p(nombre) if isinstance(nombre, int) else ctypes.cast(ctypes.c_wchar_p(nombre), ctypes.c_void_p)
    for i, b in enumerate(datos):
        bien = bien and k.UpdateResourceW(h, RT_ICON, i + 1, idioma, b, len(b))
    bien = bien and k.UpdateResourceW(h, RT_GROUP, p, idioma, tabla, len(tabla))
bien = bool(h) and k.EndUpdateResourceW(h, not bien) and bien
print('Icono de .local puesto' if bien else f'AVISO: el icono del .exe no se pudo cambiar ({ctypes.get_last_error()})')
