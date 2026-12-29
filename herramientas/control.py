"""Maneja OpenLogic sin ratón, sobre una copia del proyecto, con su servidor MCP (puerto 4820).

  python control.py abrir "C:/.../Proyecto.ardour" CARPETA   copia el proyecto en CARPETA y lo abre con los servidores encendidos
  python control.py lista                                    herramientas MCP
  python control.py usar track_set_fader_db '{"id":"79","db":-6}'
  python control.py accion Common/logic-toggle-mixer         cualquier acción registrada
  python control.py cerrar                                   cierra sin guardar la copia

Si el programa compilado es anterior a action_run, las acciones van por OSC (3819) y no hay respuesta.
En ese caso los dos servidores escuchan en toda la red y sin contraseña: cerrar siempre al terminar.
"""
import json, os, re, shutil, socket, subprocess, sys, tempfile, time, urllib.request
from pathlib import Path

BIN = Path(__file__).resolve().parent.parent / 'OpenLogic' / 'bin'
RECIENTES = Path(os.environ['LOCALAPPDATA']) / 'OpenLogic9' / 'recent'
PID = Path(tempfile.gettempdir()) / 'openlogic-control.pid'


def rpc(metodo, espera=15, **p):
    d = json.dumps({'jsonrpc': '2.0', 'id': 1, 'method': metodo, 'params': p}).encode()
    r = urllib.request.Request('http://127.0.0.1:4820/mcp', d, {'Content-Type': 'application/json'})
    return json.load(urllib.request.urlopen(r, timeout=espera))


def usar(nombre, **a):
    r = rpc('tools/call', name=nombre, arguments=a)
    if 'error' in r:
        raise RuntimeError(r['error']['message'])
    return r['result'].get('structuredContent', r['result'])


def nuevo():
    """El programa compilado tiene las herramientas de la interfaz."""
    return b'"action_run"' in (BIN.parent / 'lib/ardour9/surfaces/ardour_mcp_http.dll').read_bytes()


def accion(ruta):
    if nuevo():
        return usar('action_run', path=ruta)
    def z(s):
        b = s.encode() + b'\0'
        return b.ljust(-(-len(b) // 4) * 4, b'\0')
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.sendto(z('/access_action') + z(',s') + z(ruta), ('127.0.0.1', 3819))


def abrir(proyecto, carpeta):
    if b'OpenLogic.exe' in subprocess.run(['tasklist', '/FI', 'IMAGENAME eq OpenLogic.exe'], capture_output=True).stdout:
        sys.exit('OpenLogic ya está abierto.')
    proyecto = Path(proyecto)
    copia = Path(carpeta).resolve() / proyecto.parent.name
    if copia.exists():
        sys.exit(f'Ya existe {copia}')
    # Sin el .pending no pregunta si recuperar los cambios
    shutil.copytree(proyecto.parent, copia, ignore=shutil.ignore_patterns('*.pending'))
    f = copia / proyecto.name
    # Sin config el programa ignora la entrada
    osc = '' if nuevo() else r'|Open Sound Control \(OSC\)'
    t, n = re.subn(rf'<Protocol name="(MCP HTTP Server \(Experimental\){osc})"[^>]*?(/?)>',
                   r'<Protocol name="\1" config="\1" active="1"\2>', f.read_text('utf8'))
    if n != (2 if osc else 1):
        sys.exit('El proyecto no trae el servidor; guárdalo una vez con OpenLogic.')
    f.write_text(t, 'utf8', newline='\n')
    with open(copia.parent / 'salida.txt', 'w') as s:
        p = subprocess.Popen([BIN / 'OpenLogic.exe', f], cwd=BIN, stdin=subprocess.DEVNULL, stdout=s, stderr=s)
    PID.write_text(f'{p.pid}\n{copia}')
    fin = time.time() + 50
    while time.time() < fin and p.poll() is None:
        try:
            return rpc('tools/call', 1, name='session_get_info', arguments={})['result']['structuredContent']
        except (OSError, KeyError):
            time.sleep(.5)
    sys.exit('No respondió; puede haber un diálogo en pantalla.')


def olvidar(copia):
    """Quita la copia de Open Recent: el archivo alterna nombre y carpeta."""
    if not copia or not RECIENTES.exists():
        return
    l = RECIENTES.read_text('utf8').splitlines()
    pares = [p for p in zip(l[::2], l[1::2]) if Path(p[1]) != Path(copia)]
    RECIENTES.write_text(''.join(f'{a}\n{b}\n' for a, b in pares), 'utf8', newline='\n')


def cerrar():
    if PID.exists():
        pid, _, copia = PID.read_text().partition('\n')
        subprocess.run(['taskkill', '/F', '/FI', f'PID eq {pid}', '/FI', 'IMAGENAME eq OpenLogic.exe'], capture_output=True)
        PID.unlink()
        olvidar(copia)


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf8')
    o, a = (sys.argv[1:2] or [''])[0], sys.argv[2:]
    if o == 'abrir': print(abrir(*a))
    elif o == 'lista': print('\n'.join(f"{t['name']}: {t['description']}" for t in rpc('tools/list')['result']['tools']))
    elif o == 'usar': print(json.dumps(usar(a[0], **json.loads(a[1] if a[1:] else '{}')), ensure_ascii=False, indent=1))
    elif o == 'accion': print(accion(a[0]) or 'enviada')
    elif o == 'cerrar': cerrar()
    else: print(__doc__)
