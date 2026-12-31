"""Reúne OpenLogic en una carpeta que funciona sin MSYS2.
Uso: python reunir.py <ardour/build/etapa> <carpeta de salida> <raíz de ucrt64>
Se llama desde compilar.sh, después de «waf install»."""
import glob, os, re, shutil, subprocess, sys

etapa, salida, raiz = map(os.path.abspath, sys.argv[1:4])
fuente = os.path.dirname(os.path.dirname(etapa))
build = os.path.join(fuente, 'build')
binario = os.path.join(salida, 'bin')
libs = os.path.join(salida, 'lib', 'ardour9')
datos = os.path.join(salida, 'share', 'ardour9')

def copia(origen, destino):
    """Copia solo lo que cambió; así repetir la compilación es rápido."""
    if os.path.isdir(destino):
        destino = os.path.join(destino, os.path.basename(origen))
    os.makedirs(os.path.dirname(destino), exist_ok=True)
    if os.path.exists(destino):
        a, b = os.stat(origen), os.stat(destino)
        if a.st_size == b.st_size and int(a.st_mtime) == int(b.st_mtime):
            return
    shutil.copy2(origen, destino)

def arbol(origen, destino):
    for d, _, fs in os.walk(origen):
        for f in fs:
            if not f.endswith(('.dll.a', '.la')):
                copia(os.path.join(d, f), os.path.join(destino, os.path.relpath(d, origen), f))

os.makedirs(binario, exist_ok=True)

# Datos y configuración
arbol(os.path.join(etapa, 'share', 'ardour9'), datos)
arbol(os.path.join(etapa, 'etc', 'ardour9'), datos)
if os.path.isdir(os.path.join(etapa, 'share', 'locale')):
    arbol(os.path.join(etapa, 'share', 'locale'), os.path.join(datos, 'locale'))
for f in glob.glob(os.path.join(fuente, 'gtk2_ardour', 'icons', 'cursor_square', '*')):
    copia(f, os.path.join(datos, 'icons', os.path.basename(f)))
copia(os.path.join(fuente, 'COPYING'), os.path.join(salida, 'share', 'COPYING'))
copia(os.path.join(fuente, 'COPYING.GPL3'), os.path.join(salida, 'share', 'COPYING.GPL3'))

# Programa y bibliotecas propias
exes = [e for e in glob.glob(os.path.join(build, 'gtk2_ardour', 'ardour-*.exe'))]
if not exes:
    sys.exit('No existe el ejecutable: compila primero.')
copia(max(exes, key=os.path.getmtime), os.path.join(binario, 'OpenLogic.exe'))
for e in ('ardour-vst-scanner.exe', 'ardour-vst3-scanner.exe'):
    p = os.path.join(build, 'libs', 'fst', e)
    if os.path.exists(p):
        copia(p, os.path.join(binario, e))
    else:
        print('AVISO: falta', e)

p = os.path.join(build, 'vst32', 'openlogic-vst32.exe')
if os.path.exists(p):
    copia(p, os.path.join(binario, 'openlogic-vst32.exe'))

destinos = {'surfaces': 'surfaces', 'backends': 'backends', 'panners': 'panners'}
for d, _, fs in os.walk(os.path.join(build, 'libs')):
    rel = os.path.relpath(d, os.path.join(build, 'libs')).replace(os.sep, '/')
    for f in fs:
        if not f.endswith('.dll'):
            continue
        o, zona = os.path.join(d, f), rel.split('/')[0]
        if zona in destinos:
            copia(o, os.path.join(libs, destinos[zona], f))
        elif zona == 'LV2':
            continue
        elif 'vampplugins' in f:
            copia(o, os.path.join(libs, 'vamp', 'libardourvampplugins.dll'))
        elif 'vamppyin' in f:
            copia(o, os.path.join(libs, 'vamp', 'libardourvamppyin.dll'))
        elif f.startswith('suil_'):
            copia(o, os.path.join(libs, 'suil', f))
        elif 'clearlooks' in f:
            copia(o, os.path.join(salida, 'lib', 'gtk-2.0', 'engines', 'libclearlooks.la'))
            copia(o, os.path.join(libs, 'engines', f))
        else:
            copia(o, os.path.join(binario, f))
if os.path.isdir(os.path.join(build, 'libs', 'LV2')):
    arbol(os.path.join(build, 'libs', 'LV2'), os.path.join(libs, 'LV2'))
for d in glob.glob(os.path.join(raiz, 'lib', 'lv2', '*.lv2')):
    for f in glob.glob(os.path.join(d, '*.ttl')):
        copia(f, os.path.join(libs, 'LV2', os.path.basename(d), os.path.basename(f)))

# Los VST3 propios: 43 efectos (herramientas/efectos.sh) y los instrumentos (PUBLICO=1 plugins/compilar.sh)
vst3 = os.path.join(libs, 'vst3')
hay = 0
for d in ('efectos', 'publico'):
    for f in glob.glob(os.path.join(fuente, '..', 'plugins', 'build', d, '*.vst3')):
        arbol(f, os.path.join(vst3, os.path.basename(f)))
        hay += 1
quieren = len(glob.glob(os.path.join(fuente, '..', 'efectos', '*.cpp'))) + 15
if hay != quieren:
    print(f'AVISO: hay {hay} VST3 propios de {quieren}; compílalos con herramientas/efectos.sh y plugins/compilar.sh')

# Bibliotecas de MSYS2 que hacen falta, siguiendo las dependencias
objdump = os.path.join(raiz, 'bin', 'objdump.exe')
def importa(f):
    r = subprocess.run([objdump, '-p', f], capture_output=True, text=True, errors='replace').stdout
    return re.findall(r'DLL Name: (\S+)', r)
pend, vistas = [], set()
for d, _, fs in os.walk(salida):
    pend += [os.path.join(d, f) for f in fs if f.lower().endswith(('.dll', '.exe')) or f == 'libclearlooks.la']
propias = {f.lower() for f in os.listdir(binario)}
while pend:
    for n in importa(pend.pop()):
        if n.lower() in vistas:
            continue
        vistas.add(n.lower())
        o = os.path.join(raiz, 'bin', n)
        # libjack la aporta el instalador de JACK, si existe
        if os.path.exists(o) and n.lower() not in propias:
            copia(o, os.path.join(binario, n)); pend.append(o)
        elif os.path.exists(o):
            pend.append(o)

if os.path.isdir(os.path.join(raiz, 'etc', 'fonts')):
    arbol(os.path.join(raiz, 'etc', 'fonts'), os.path.join(salida, 'etc', 'fonts'))

total = sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(salida) for f in fs)
print(f'Reunido en {salida} ({total / 1e6:.0f} MB)')
