"""Hace los paquetes de OpenLogic a partir de lo compilado con «compilar.ps1 -Publico».
Uso: python empaquetar.py [CARPETA DE SALIDA] [--rapido]
Deja en paquetes/<versión>: OpenLogic-Setup.exe, su firma, el .zip y SHA256.txt.
--rapido: solo el instalador, sin .zip (para probar). Necesita Inno Setup 6."""
import hashlib, os, re, shutil, struct, subprocess, sys, time, zipfile
from pathlib import Path

raiz = Path(__file__).resolve().parent.parent
carpeta = raiz / 'OpenLogic'
aqui = raiz / 'herramientas'
args = [a for a in sys.argv[1:] if not a.startswith('--')]
rapido = '--rapido' in sys.argv

h = (raiz / 'ardour/gtk2_ardour/logic_version.h').read_text('utf8')
version = re.search(r'VERSION "([\d.]+)"', h)[1]
etapa = re.search(r'STAGE "(\w*)"', h)[1]
if re.search(r'NUMBERS ([\d,]+)', h)[1] != version.replace('.', ',') + ',0':
    sys.exit('logic_version.h: OPENLOGIC_VERSION y OPENLOGIC_NUMBERS no coinciden')
if version.encode() not in (carpeta / 'bin/OpenLogic.exe').read_bytes():
    sys.exit(f'OpenLogic.exe no es la {version}: compila primero')
# La 0.6.0 salió con el icono viejo dentro del .exe: que no se repita
b = (raiz / 'ardour/gtk2_ardour/icons/OpenLogic.ico').read_bytes()
n, desde = max(struct.unpack('<II', b[6 + 16 * i + 8:6 + 16 * i + 16]) for i in range(struct.unpack('<H', b[4:6])[0]))
if b[desde:desde + n] not in (carpeta / 'bin/OpenLogic.exe').read_bytes():
    sys.exit('OpenLogic.exe no lleva el icono de OpenLogic.ico: compila con -Publico')
if (raiz / '.local/icono.png').exists():
    ico = (raiz / 'ardour/gtk2_ardour/resources/OpenLogic-icon_256px.png').read_bytes()
    if (carpeta / 'share/ardour9/resources/OpenLogic-icon_256px.png').read_bytes() != ico:
        sys.exit('Lleva el icono de .local: compila con -Publico')

salida = Path(args[0]).resolve() if args else raiz / 'paquetes' / version
salida.mkdir(parents=True, exist_ok=True)
todos = sorted(f for f in carpeta.rglob('*') if f.is_file())
(salida / 'files.txt').write_text('\r\n'.join(str(f.relative_to(carpeta)) for f in todos) + '\r\n', 'utf8', newline='')

iscc = next((p for p in (Path(os.environ[v]) / s / 'ISCC.exe' for v, s in (
    ('LOCALAPPDATA', 'Programs/Inno Setup 6'), ('ProgramFiles(x86)', 'Inno Setup 6'), ('ProgramFiles', 'Inno Setup 6'))) if p.exists()), None)
if not iscc:
    sys.exit('Falta Inno Setup 6: winget install JRSoftware.InnoSetup')
t = time.time()
r = subprocess.run([iscc, '/Q', f'/DVersion={version}', f'/DEtapa={etapa}', f'/DCarpeta={carpeta}', f'/DSalida={salida}',
                    aqui / 'instalador/openlogic.iss'])
if r.returncode:
    sys.exit('Inno Setup falló')
setup = salida / 'OpenLogic-Setup.exe'
subprocess.run([sys.executable, aqui / 'firmar.py', 'firmar', setup, version], check=True)
hechos = [setup]
if not rapido:
    z = salida / 'OpenLogic-windows-x64.zip'
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as a:
        for f in todos:
            a.write(f, Path('OpenLogic') / f.relative_to(carpeta))
        a.writestr('OpenLogic/install.ini', 'Kind=zip\r\nUpdates=1\r\nStamp=zip\r\n')
    hechos.append(z)
(salida / 'files.txt').unlink()
(salida / 'SHA256.txt').write_text(''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n' for f in hechos), 'ascii')
for f in hechos:
    print(f'{f.name}: {f.stat().st_size / 1e6:.0f} MB')
print(f'{salida} ({time.time() - t:.0f} s)')
