"""Compila openlogic-vst32.exe, el proceso de 32 bits que abre los VST2 de 32 bits.
Uso: python vst32.py <carpeta de salida>
El MSYS2 de 64 bits no compila para 32, así que usa el Visual C++ del equipo. Si no
está, avisa y sigue: OpenLogic funciona igual, sin esos plug-ins."""
import glob, os, subprocess, sys

raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fst = os.path.join(raiz, 'ardour', 'libs', 'fst')
salida = os.path.abspath(sys.argv[1])
exe = os.path.join(salida, 'openlogic-vst32.exe')
fuentes = [os.path.join(fst, 'vst32_host.cc'), os.path.join(fst, 'vst32_protocol.h'),
           os.path.join(raiz, 'ardour', 'libs', 'ardour', 'ardour', 'vestige', 'vestige.h'), os.path.abspath(__file__)]

def ultima(*patrones):
    r = [d for p in patrones for d in glob.glob(p)]
    return max(r, key=lambda d: [int(n) if n.isdigit() else 0 for n in os.path.basename(d).split('.')]) if r else None

if os.path.exists(exe) and os.path.getmtime(exe) >= max(map(os.path.getmtime, fuentes)):
    sys.exit(0)
pf = [os.environ.get('ProgramFiles', r'C:\Program Files'), os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')]
vc = ultima(*[os.path.join(p, 'Microsoft Visual Studio', '*', '*', 'VC', 'Tools', 'MSVC', '*') for p in pf])
sdk = ultima(os.path.join(pf[1], 'Windows Kits', '10', 'Lib', '10.*'))
cl = vc and os.path.join(vc, 'bin', 'Hostx64', 'x86', 'cl.exe')
if not (cl and sdk and os.path.exists(cl) and os.path.exists(os.path.join(vc, 'lib', 'x86', 'libcmt.lib'))):
    print('AVISO: sin Visual C++ de 32 bits no se compila openlogic-vst32.exe: los VST2 de 32 bits no se podrán abrir.')
    sys.exit(0)
inc = os.path.join(os.path.dirname(os.path.dirname(sdk)), 'Include', os.path.basename(sdk))
e = dict(os.environ)
e['INCLUDE'] = ';'.join([os.path.join(vc, 'include')] + [os.path.join(inc, d) for d in ('ucrt', 'um', 'shared')])
e['LIB'] = ';'.join([os.path.join(vc, 'lib', 'x86')] + [os.path.join(sdk, d, 'x86') for d in ('ucrt', 'um')])
os.makedirs(salida, exist_ok=True)
r = subprocess.run([cl, '/nologo', '/O2', '/MT', '/W3', '/EHsc', '/utf-8', '/DUNICODE', '/D_UNICODE', '/D_CRT_SECURE_NO_WARNINGS',
                    '/I' + os.path.join(raiz, 'ardour', 'libs', 'ardour'), '/I' + fst, fuentes[0],
                    '/Fe' + exe, '/Fo' + os.path.join(salida, 'vst32_host.obj'),
                    '/link', '/SUBSYSTEM:WINDOWS', '/LARGEADDRESSAWARE', 'user32.lib', 'gdi32.lib', 'ole32.lib', 'shell32.lib'], env=e)
sys.exit(r.returncode)
