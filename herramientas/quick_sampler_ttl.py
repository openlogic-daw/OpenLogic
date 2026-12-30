"""Escribe a-quicksampler.ttl.in a partir de params.h. Pasarlo tras cambiar la tabla:
    python herramientas/quick_sampler_ttl.py"""
import pathlib, re

aqui = pathlib.Path(__file__).resolve().parent.parent / 'ardour/libs/plugins/a-quicksampler.lv2'
texto = re.sub(r' *\\\n', '\n', (aqui / 'params.h').read_text(encoding='utf-8'))

macros = {m[1]: (m[2], m[3]) for m in re.finditer(r'#define (QS_\w+)\(([^)]*)\)((?:\n\t.*)+)', texto)}
cuerpo = re.search(r'#define QS_PARAMS *((?:\n\t.*)+)', texto)[1]

def trozos(s):
    return [t.strip() for t in re.findall(r'(?:"[^"]*"|[^,"])+', s)]

def abre(s):
    def una(m):
        args, dentro = macros[m[1]]
        valores = dict(zip(trozos(args), trozos(m[2])))
        def cambia(t):
            if t[0].startswith('"'):
                return t[0]
            if t[0].startswith('#'):
                return f'"{valores[t[0][1:]]}"'
            return valores.get(t[0], t[0])
        for a, v in valores.items():
            dentro = re.sub(rf'##{a}##|##{a}\b|\b{a}##', lambda _: v, dentro)
        return re.sub(r'"[^"]*"|#\w+|[A-Za-z_]\w*', cambia, dentro)
    return re.sub(r'(QS_\w+) \(([^)]*)\)', una, s)

filas = []
for m in re.finditer(r'QS \(((?:"[^"]*"|[^)"])*)\)', abre(cuerpo)):
    partes = trozos(m[1])
    nombre = ''.join(re.findall(r'"([^"]*)"', partes[1]))
    filas.append((partes[0], nombre, *map(float, partes[2:5]), partes[5]))
assert len({f[0] for f in filas}) == len(filas) and len({f[1] for f in filas}) == len(filas)

clase = {'F': '', 'I': 'lv2:integer', 'B': 'lv2:integer, lv2:toggled', 'L': 'pprop:logarithmic'}
puertos = []
for i, (s, n, lo, hi, d, k) in enumerate(filas):
    assert lo <= d <= hi, s
    p = f'''		a lv2:InputPort, lv2:ControlPort ;
		lv2:index {i + 5} ;
		lv2:symbol "{s}" ;
		lv2:name "{n}" ;
		lv2:default {d} ;
		lv2:minimum {lo} ;
		lv2:maximum {hi} ;'''
    if clase[k]:
        p += f'\n		lv2:portProperty {clase[k]} ;'
    puertos.append(p)

cabeza = (aqui / 'cabecera.ttl').read_text(encoding='utf-8')
pie = f'''		a lv2:InputPort, lv2:ControlPort ;
		lv2:index {len(filas) + 5} ;
		lv2:symbol "enable" ;
		lv2:name "Enable" ;
		lv2:default 1 ;
		lv2:minimum 0 ;
		lv2:maximum 1 ;
		lv2:portProperty lv2:integer, lv2:toggled ;
		lv2:designation lv2:enabled ;'''
salida = cabeza.rstrip() + ' , [\n' + '\n	] , [\n'.join(puertos + [pie]) + '\n	] .\n'
(aqui / 'a-quicksampler.ttl.in').write_text(salida, encoding='utf-8', newline='\n')
print(len(filas), 'controles')
