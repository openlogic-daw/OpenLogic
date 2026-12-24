// Convierte maqueta/iconos.js en trazados absolutos (M L C Z) para gtk2_ardour/logic_icons_data.h
// Uso: node herramientas/iconos.mjs
import { readFileSync, writeFileSync } from 'fs';
const ICONOS = new Function(readFileSync('maqueta/iconos.js', 'utf8') + ';return ICONOS')();
const por = (a, b) => [a[0]*b[0]+a[2]*b[1], a[1]*b[0]+a[3]*b[1], a[0]*b[2]+a[2]*b[3], a[1]*b[2]+a[3]*b[3], a[0]*b[4]+a[2]*b[5]+a[4], a[1]*b[4]+a[3]*b[5]+a[5]];
const nums = s => (s.match(/[-+]?(?:\d*\.\d+|\d+\.?)(?:e[-+]?\d+)?/gi) || []).map(Number);
function transformar(m, t) {
  for (const [, f, a] of (t || '').matchAll(/(\w+)\(([^)]*)\)/g)) {
    const n = nums(a);
    if (f === 'translate') m = por(m, [1, 0, 0, 1, n[0], n[1] || 0]);
    if (f === 'scale') m = por(m, [n[0], 0, 0, n[1] ?? n[0], 0, 0]);
    if (f === 'rotate') {
      const r = n[0] * Math.PI / 180, c = Math.cos(r), s = Math.sin(r), [x, y] = [n[1] || 0, n[2] || 0];
      m = por(por(por(m, [1, 0, 0, 1, x, y]), [c, s, -s, c, 0, 0]), [1, 0, 0, 1, -x, -y]);
    }
  }
  return m;
}
// Arco SVG a curvas de Bézier
function arco(x1, y1, rx, ry, phi, fa, fs, x2, y2) {
  if (!rx || !ry) return [['L', x2, y2]];
  phi *= Math.PI / 180; rx = Math.abs(rx); ry = Math.abs(ry);
  const c = Math.cos(phi), s = Math.sin(phi), dx = (x1 - x2) / 2, dy = (y1 - y2) / 2;
  const xp = c * dx + s * dy, yp = -s * dx + c * dy;
  const l = xp * xp / rx / rx + yp * yp / ry / ry;
  if (l > 1) { rx *= Math.sqrt(l); ry *= Math.sqrt(l); }
  const den = rx * rx * yp * yp + ry * ry * xp * xp;
  let k = den ? Math.sqrt(Math.max(0, (rx * rx * ry * ry - den) / den)) : 0;
  if (fa === fs) k = -k;
  const cxp = k * rx * yp / ry, cyp = -k * ry * xp / rx;
  const cx = c * cxp - s * cyp + (x1 + x2) / 2, cy = s * cxp + c * cyp + (y1 + y2) / 2;
  const a1 = Math.atan2((yp - cyp) / ry, (xp - cxp) / rx), a2 = Math.atan2((-yp - cyp) / ry, (-xp - cxp) / rx);
  let d = a2 - a1;
  if (fs && d < 0) d += 2 * Math.PI;
  if (!fs && d > 0) d -= 2 * Math.PI;
  const n = Math.max(1, Math.ceil(Math.abs(d) / (Math.PI / 2) - 1e-6)), t = d / n, al = 4 / 3 * Math.tan(t / 4), out = [];
  const p = (a, ax, ay) => { const u = rx * ax, v = ry * ay; return [c * u - s * v + cx, s * u + c * v + cy]; };
  for (let i = 0; i < n; i++) {
    const a = a1 + i * t, b = a + t;
    out.push(['C', ...p(0, Math.cos(a) - al * Math.sin(a), Math.sin(a) + al * Math.cos(a)), ...p(0, Math.cos(b) + al * Math.sin(b), Math.sin(b) - al * Math.cos(b)), ...(i === n - 1 ? [x2, y2] : p(0, Math.cos(b), Math.sin(b)))]);
  }
  return out;
}
const CANT = { m: 2, l: 2, h: 1, v: 1, c: 6, s: 4, q: 4, a: 7, z: 0 };
function trazado(d) {
  const out = []; let x = 0, y = 0, x0 = 0, y0 = 0, px = null, py = null;
  let i = 0, cmd = '';
  const leer = bandera => {
    const r = bandera ? /^[\s,]*([01])/ : /^[\s,]*([-+]?(?:\d*\.\d+|\d+\.?)(?:e[-+]?\d+)?)/i;
    const m = d.slice(i).match(r); if (!m) throw new Error('mal trazado ' + d.slice(i)); i += m[0].length; return +m[1];
  };
  while (/\S/.test(d.slice(i))) {
    const m = d.slice(i).match(/^[\s,]*([a-z])/i);
    if (m) { cmd = m[1]; i += m[0].length; }
    const l = cmd.toLowerCase(), rel = cmd === l, n = [];
    for (let j = 0; j < CANT[l]; j++) n.push(leer(l === 'a' && (j === 3 || j === 4)));
    if (rel && 'mlcsq'.includes(l)) for (let j = 0; j < n.length; j += 2) { n[j] += x; n[j + 1] += y; }
    if (rel && l === 'a') { n[5] += x; n[6] += y; }
    let cx = null, cy = null;
    if (l === 'm') { out.push(['M', n[0], n[1]]); [x, y] = [x0, y0] = n; cmd = rel ? 'l' : 'L'; }
    else if (l === 'l') { out.push(['L', ...n]); [x, y] = n; }
    else if (l === 'h') { x = rel ? x + n[0] : n[0]; out.push(['L', x, y]); }
    else if (l === 'v') { y = rel ? y + n[0] : n[0]; out.push(['L', x, y]); }
    else if (l === 'c') { out.push(['C', ...n]); [cx, cy, x, y] = n.slice(2); }
    else if (l === 's') { out.push(['C', px === null ? x : 2 * x - px, px === null ? y : 2 * y - py, ...n]); [cx, cy, x, y] = n; }
    else if (l === 'q') { const [a, b, u, v] = n; out.push(['C', x + 2 / 3 * (a - x), y + 2 / 3 * (b - y), u + 2 / 3 * (a - u), v + 2 / 3 * (b - v), u, v]); [x, y] = [u, v]; }
    else if (l === 'a') { out.push(...arco(x, y, ...n)); [x, y] = n.slice(5); }
    else if (l === 'z') { out.push(['Z']); [x, y] = [x0, y0]; }
    px = cx; py = cy;
  }
  return out;
}
const rect = a => {
  const [x, y, w, h] = [+a.x || 0, +a.y || 0, +a.width, +a.height], r = Math.min(+a.rx || 0, w / 2, h / 2);
  return r ? `M${x + r} ${y}H${x + w - r}A${r} ${r} 0 0 1 ${x + w} ${y + r}V${y + h - r}A${r} ${r} 0 0 1 ${x + w - r} ${y + h}H${x + r}A${r} ${r} 0 0 1 ${x} ${y + h - r}V${y + r}A${r} ${r} 0 0 1 ${x + r} ${y}Z` : `M${x} ${y}H${x + w}V${y + h}H${x}Z`;
};
const elipse = (cx, cy, rx, ry) => `M${cx - rx} ${cy}A${rx} ${ry} 0 0 1 ${cx + rx} ${cy}A${rx} ${ry} 0 0 1 ${cx - rx} ${cy}Z`;
const INSTR = new Set('piano bajo audio midi sinte bateria bombo caja charles tom platillo percusion voz'.split(' '));
const lineas = [];
for (const [nombre, svg] of Object.entries(ICONOS)) {
  const pila = [{ m: [1, 0, 0, 1, 0, 0], c: '', w: INSTR.has(nombre) ? 1.4 : 1.7 }];
  for (const [, cierre, tag, attrs, solo] of svg.matchAll(/<(\/?)(\w+)((?:\s+[\w-]+="[^"]*")*)\s*(\/?)>/g)) {
    if (cierre) { pila.pop(); continue; }
    const a = Object.fromEntries([...attrs.matchAll(/([\w-]+)="([^"]*)"/g)].map(m => [m[1], m[2]]));
    const p = pila.at(-1), e = { m: transformar(p.m, a.transform), c: a.class || p.c, w: a['stroke-width'] ? +a['stroke-width'] : p.w };
    if (tag === 'g') { if (!solo) pila.push(e); continue; }
    const d = tag === 'path' ? a.d : tag === 'rect' ? rect(a) : tag === 'circle' ? elipse(+a.cx, +a.cy, +a.r, +a.r) : elipse(+a.cx, +a.cy, +a.rx, +a.ry);
    const f = v => (+v.toFixed(2)).toString();
    const t = trazado(d).map(([k, ...n]) => {
      const q = []; for (let j = 0; j < n.length; j += 2) q.push(f(e.m[0] * n[j] + e.m[2] * n[j + 1] + e.m[4]), f(e.m[1] * n[j] + e.m[3] * n[j + 1] + e.m[5]));
      return k + q.join(' ');
    }).join('');
    const modo = e.c === 'r' ? (a['fill-rule'] === 'evenodd' ? 'e' : 'f') : e.c === 'h' ? 'h' : e.c === 'H' ? 'H' : 's';
    lineas.push(`\t{ "${nombre}", '${modo}', ${f(e.w * Math.sqrt(Math.abs(e.m[0] * e.m[3] - e.m[1] * e.m[2])))}f, "${t}" },`);
  }
}
writeFileSync('ardour/gtk2_ardour/logic_icons_data.h', '/* Generated by herramientas/iconos.mjs from maqueta/iconos.js. Do not edit. */\n' + lineas.join('\n') + '\n');
console.log(Object.keys(ICONOS).length, 'iconos,', lineas.length, 'trazos');
