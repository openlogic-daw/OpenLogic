"""Firma de las actualizaciones de OpenLogic (ECDSA P-256).
  python firmar.py crear                    crea la clave, si no existe, y la cabecera con la parte pública
  python firmar.py firmar ARCHIVO VERSION   escribe ARCHIVO.sig
  python firmar.py probar ARCHIVO VERSION   comprueba ARCHIVO.sig con la clave que lleva el programa
La clave está en .local/firma, fuera de git. Si se pierde, los OpenLogic ya instalados no
aceptan más actualizaciones: guarda una copia en otro sitio y no la compartas."""
import base64, hashlib, re, sys
from pathlib import Path
from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature, encode_dss_signature

raiz = Path(__file__).resolve().parent.parent
CLAVE = raiz / '.local' / 'firma' / 'openlogic-actualizaciones.pem'
CABECERA = raiz / 'ardour' / 'gtk2_ardour' / 'logic_update_key.h'

def mensaje(f, version):
    h = hashlib.sha256()
    with open(f, 'rb') as a:
        while b := a.read(1 << 20):
            h.update(b)
    return f'OpenLogic {version} {h.hexdigest()}'.encode()

def crear():
    if CLAVE.exists():
        sys.exit(f'Ya existe {CLAVE}: no se cambia.')
    k = ec.generate_private_key(ec.SECP256R1())
    CLAVE.parent.mkdir(parents=True, exist_ok=True)
    CLAVE.write_bytes(k.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    n = k.public_key().public_numbers()
    b = n.x.to_bytes(32, 'big') + n.y.to_bytes(32, 'big')
    filas = '\n'.join('\t' + ' '.join(f'0x{c:02x},' for c in b[i:i + 16]) for i in range(0, 64, 16))
    CABECERA.write_text('/* OpenLogic: the public key of the updates. Made by herramientas/firmar.py */\n#pragma once\n\n'
                        f'static const unsigned char update_key[64] = {{\n{filas}\n}};\n', 'utf8', newline='\n')
    print('Clave creada en', CLAVE)

def firmar(f, version):
    k = serialization.load_pem_private_key(CLAVE.read_bytes(), None)
    r, s = decode_dss_signature(k.sign(mensaje(f, version), ec.ECDSA(hashes.SHA256())))
    Path(f'{f}.sig').write_text(base64.b64encode(r.to_bytes(32, 'big') + s.to_bytes(32, 'big')).decode(), 'ascii')
    probar(f, version)

def probar(f, version):
    b = bytes(int(x, 16) for x in re.findall(r'0x(..)', CABECERA.read_text('utf8')))
    p = ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), b'\x04' + b)
    s = base64.b64decode(Path(f'{f}.sig').read_text('ascii'))
    try:
        p.verify(encode_dss_signature(int.from_bytes(s[:32], 'big'), int.from_bytes(s[32:], 'big')), mensaje(f, version), ec.ECDSA(hashes.SHA256()))
    except InvalidSignature:
        sys.exit('La firma NO vale')
    print('Firma correcta:', f)

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['crear']:
        crear()
    elif len(a) == 3 and a[0] in ('firmar', 'probar'):
        globals()[a[0]](a[1], a[2])
    else:
        sys.exit(__doc__)
