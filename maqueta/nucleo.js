// Estado, utilidades, deshacer y motor de animación.
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];
const lim = (v, a, b) => Math.max(a, Math.min(b, v));
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

const E = {
  pistas: proyectoEjemplo(), buses: BUSES(),
  out: pista('Stereo Out', 'audio', 'magenta', 'salida', -2.7, [], { fx: [{ id: uid(), n: 'Multipressor', on: true }, { id: uid(), n: 'Limiter', on: true }], salida: null }),
  master: pista('Master', 'audio', 'violeta', 'master', 0, [], { salida: null }),
  bpm: 112, total: 320, pos: 32, tocando: false, grabando: null,
  ciclo: { on: true, a: 32, b: 48 },
  z: 30, zObj: 30, fh: 44, hw: 492,
  selR: new Set(), selP: new Set(), marq: null, ed: null, selN: new Set(),
  her1: 'puntero', her2: 'marquee', ctrl: false,
  ajuste: 'Smart', ajusteOn: true, arrastre: 'No Overlap', catch: true,
  auto: false, globales: true, foco: 'pistas',
  cuenta: true, metro: true, ondaZoom: 1,
  explorador: false, inspector: true, ayuda: false, herramientas: false, inferior: null, derecha: null,
  lcd: 'completo', mezVista: 'All', pz: 84, plugs: [],
  marcadores: GLOBALES.marcadores.map(m => [...m]),
};
E.selP.add(E.pistas[3].id);

const buscaP = id => E.pistas.find(p => p.id === id) || E.buses.find(p => p.id === id) || (E.out.id === id ? E.out : E.master.id === id ? E.master : null);
const buscaR = id => { for (const p of E.pistas) for (const r of p.regiones) if (r.id === id) return [r, p]; return []; };
const hijas = p => E.pistas.filter(q => q.padre === p.id);
const pistaSel = () => E.pistas.find(p => E.selP.has(p.id)) || E.pistas[0];
const finR = r => r.ini + r.dur + r.bucle;
const visibles = () => E.pistas.filter(p => !p.padre || buscaP(p.padre)?.abierta);

// ---------- Deshacer ----------
const historia = [], futuro = [];
const foto = () => JSON.stringify({ p: E.pistas, m: E.marcadores }, (k, v) => k[0] === '_' ? undefined : v);
function guardar() { historia.push(foto()); if (historia.length > 80) historia.shift(); futuro.length = 0; }
function restaurar(de, a) {
  if (!de.length) return aviso(de === historia ? 'Nothing to undo' : 'Nothing to redo');
  a.push(foto());
  const d = JSON.parse(de.pop());
  conFlip(() => { E.pistas = d.p; E.marcadores = d.m; limpiarSel(); renderTodo(); });
}
const deshacer = () => restaurar(historia, futuro), rehacer = () => restaurar(futuro, historia);
function limpiarSel() {
  const rs = new Set(E.pistas.flatMap(p => p.regiones.map(r => r.id))), ps = new Set(E.pistas.map(p => p.id));
  for (const i of E.selR) if (!rs.has(i)) E.selR.delete(i);
  for (const i of E.selP) if (!ps.has(i) && !['out'].includes(i) && !E.buses.some(b => b.id === i)) E.selP.delete(i);
  if (!E.selP.size && E.pistas[0]) E.selP.add(E.pistas[0].id);
  if (E.ed && !rs.has(E.ed)) E.ed = null;
}

// ---------- Formatos ----------
const coma = (v, d = 1) => (Object.is(v, -0) ? 0 : v).toFixed(d);
const dbTxt = v => v <= -60 ? '-∞' : coma(Math.abs(v) < .05 ? 0 : v);
function posLista(b, largo) {
  const o = largo ? 0 : 1; b = Math.max(0, b) + 1e-6;
  return [Math.floor(b / 4) + o, Math.floor(b % 4) + o, Math.floor((b % 1) * 4) + o, Math.floor(((b * 4) % 1) * 240) + o];
}
const posTxt = (b, l) => posLista(b, l).join(' ');
const difTxt = b => (b < 0 ? '−' : '+') + posTxt(Math.abs(b), true);
const NOMBRES = ['C', 'C♯', 'D', 'D♯', 'E', 'F', 'F♯', 'G', 'G♯', 'A', 'A♯', 'B'];
const nomNota = n => NOMBRES[n % 12] + (Math.floor(n / 12) - 2);

// ---------- Volumen ----------
const dbAPos = d => d <= -60 ? 0 : Math.pow((d + 60) / 66, 2.3);
const posADb = p => p <= 0 ? -60 : lim(66 * Math.pow(p, 1 / 2.3) - 60, -60, 6);

// ---------- Ajuste a la rejilla ----------
function paso(z = E.z) {
  switch (E.ajuste) {
    case 'Bar': return 4; case 'Beat': return 1; case 'Division': return .25; case 'Frames': return 1 / 32;
    default: return z >= 90 ? .25 : z >= 44 ? .5 : z >= 12 ? 1 : 4;
  }
}
const ajustar = (b, z) => E.ajusteOn ? Math.round(b / paso(z)) * paso(z) : Math.round(b * 64) / 64;

// ---------- Animación ----------
// Los tiempos y curvas están explicados en docs/animaciones.md
let Z = 1;            // escala general de la maqueta
let LENTO = 1;        // 1 normal, 5 = animaciones lentas
const REDUCIDO = matchMedia('(prefers-reduced-motion: reduce)');
const SALIDA = 'cubic-bezier(.32,.72,0,1)';
// Muelle amortiguado convertido en una curva linear() de CSS
function muelle(rebote = .2, n = 28) {
  const z = 1 - rebote, w = 7.5, wd = w * Math.sqrt(Math.max(1e-4, 1 - z * z)), s = [];
  for (let i = 0; i <= n; i++) { const t = i / n; s.push(i === n ? 1 : +(1 - Math.exp(-z * w * t) * (Math.cos(wd * t) + z * w / wd * Math.sin(wd * t))).toFixed(4)); }
  return `linear(${s.join(',')})`;
}
const MUELLE = muelle(.22), MUELLE_SUAVE = muelle(.08);
document.documentElement.style.setProperty('--muelle', MUELLE);

function anima(el, marcos, ms, curva = SALIDA, x = {}) {
  const a = el.animate(marcos, { duration: REDUCIDO.matches ? 1 : ms * LENTO, easing: curva, ...x });
  a.finished.catch(() => { });
  return a;
}
function salir(el, marcos, ms, curva) { const a = anima(el, marcos, ms, curva, { fill: 'forwards' }); const fin = () => el.remove(); a.onfinish = fin; setTimeout(fin, ms * LENTO + 150); }
function tween(a, b, ms, f, fin) {
  if (REDUCIDO.matches) { f(b); return fin?.(); }
  const t0 = performance.now(), d = ms * LENTO;
  (function p(t) { const k = lim((t - t0) / d, 0, 1), e = 1 - Math.pow(1 - k, 3); f(a + (b - a) * e); k < 1 ? requestAnimationFrame(p) : fin?.(); })(t0);
}

// Mide, cambia y anima la diferencia. Lo nuevo aparece y lo borrado se desvanece.
function conFlip(cambio, { sin = new Set(), pop = true } = {}) {
  const medir = () => new Map($$('#contenido [data-flip]').filter(e => e.offsetHeight).map(e => [e.dataset.flip, [e, e.getBoundingClientRect()]]));
  const cont = $('#contenido'), o = cont.getBoundingClientRect(), antes = medir();
  cambio();
  const despues = medir();
  for (const [k, [el, r]] of despues) {
    if (sin.has(k)) continue;
    const v = antes.get(k);
    if (!v) { if (pop && el.classList.contains('reg')) anima(el, [{ opacity: 0, transform: 'scale(.94)' }, { opacity: 1, transform: 'none' }], 260, MUELLE); continue; }
    let dx = (v[1].left - r.left) / Z, dy = (v[1].top - r.top) / Z;
    if (el.classList.contains('reg')) { // la fila ya se mueve: solo cuenta la diferencia respecto a ella
      const f = el.closest('.fila'), a = f && antes.get(f.dataset.flip);
      if (a) dy -= (a[1].top - f.getBoundingClientRect().top) / Z;
    }
    if (Math.abs(dx) > .6 || Math.abs(dy) > .6) anima(el, [{ transform: `translate(${dx}px,${dy}px)` }, { transform: 'none' }], 300, MUELLE_SUAVE);
  }
  for (const [k, [el, r]] of antes) if (!despues.has(k) && !sin.has(k) && el.classList.contains('reg')) {
    const g = el.cloneNode(true); g.removeAttribute('data-flip'); g.removeAttribute('data-reg'); g.classList.add('fantasma-fin');
    const c0 = el.querySelector('canvas'), c1 = g.querySelector('canvas'); if (c0 && c1 && c0.width) c1.getContext('2d').drawImage(c0, 0, 0);
    g.style.cssText += `;left:${(r.left - o.left) / Z}px;top:${(r.top - o.top) / Z}px;width:${r.width / Z}px;height:${r.height / Z}px`;
    cont.append(g); salir(g, [{ opacity: 1, transform: 'none' }, { opacity: 0, transform: 'scale(.92)' }], 170, 'ease-out');
  }
}

// ---------- Arrastre genérico ----------
// mover(dx, dy, evento) recibe píxeles de la maqueta. Esc cancela.
function arrastrar(e, { mover, soltar, cancelar, umbral = 0, cursor }) {
  e.preventDefault();
  let activo = !umbral, ult = e, fin = false;
  const x0 = e.clientX, y0 = e.clientY;
  if (cursor) { document.body.classList.add('arrastrando'); document.body.style.setProperty('--cur', cursor); }
  const m = ev => {
    ult = ev; const dx = (ev.clientX - x0) / Z, dy = (ev.clientY - y0) / Z;
    if (!activo && Math.hypot(dx, dy) < umbral) return;
    activo = true; mover?.(dx, dy, ev);
  };
  const cierra = ok => {
    if (fin) return; fin = true;
    removeEventListener('pointermove', m); removeEventListener('pointerup', u); removeEventListener('pointercancel', c); removeEventListener('keydown', k, true); removeEventListener('keyup', k, true);
    document.body.classList.remove('arrastrando');
    ok ? soltar?.(activo, ult) : (cancelar || soltar)?.(false, ult);
  };
  const u = ev => { ult = ev; cierra(true); }, c = () => cierra(false);
  const k = ev => { if (ev.key === 'Escape') { ev.stopPropagation(); ev.preventDefault(); cierra(false); } else if (ev.key === 'Alt') { ev.preventDefault(); if (activo) mover?.((ult.clientX - x0) / Z, (ult.clientY - y0) / Z, { clientX: ult.clientX, clientY: ult.clientY, altKey: ev.type === 'keydown', shiftKey: ev.shiftKey }); } };
  addEventListener('pointermove', m); addEventListener('pointerup', u); addEventListener('pointercancel', c); addEventListener('keydown', k, true); addEventListener('keyup', k, true);
}

// ---------- Avisos y burbuja ----------
let avisoEl, avisoT;
function aviso(t) {
  clearTimeout(avisoT);
  if (!avisoEl?.isConnected) { avisoEl = document.createElement('div'); avisoEl.className = 'aviso'; avisoEl.setAttribute('role', 'status'); $('#capas').append(avisoEl); anima(avisoEl, [{ opacity: 0, transform: 'translate(-50%,14px) scale(.96)' }, { opacity: 1, transform: 'translate(-50%,0)' }], 320, MUELLE); }
  avisoEl.textContent = t; ponerVidrio(avisoEl, false, 19);
  avisoT = setTimeout(() => { const a = avisoEl; avisoEl = null; salir(a, [{ opacity: 1 }, { opacity: 0 }], 260, 'ease-in'); }, 2000);
}
const noEsta = t => aviso(`“${t.replace(/…$/, '')}” isn’t in the mockup yet`);

let burb;
function burbuja(html, x, y) {
  if (!burb) { burb = document.createElement('div'); burb.className = 'burbuja'; $('#capas').append(burb); anima(burb, [{ opacity: 0, transform: 'translateY(4px)' }, { opacity: 1, transform: 'none' }], 120, 'ease-out'); }
  burb.innerHTML = html;
  const w = burb.offsetWidth, h = burb.offsetHeight;
  burb.style.left = lim(x / Z, 6, innerWidth / Z - w - 6) + 'px'; burb.style.top = lim(y / Z, 6, innerHeight / Z - h - 6) + 'px';
}
function sinBurbuja() { if (burb) { salir(burb, [{ opacity: 1 }, { opacity: 0 }], 120, 'ease-in'); burb = null; } }
const filasB = (tit, fs) => `<b>${tit}</b><table>${fs.map(([a, b, c, blanco]) => `<tr><td>${a}:</td><td class="${blanco ? 'bl' : ''}">${b}</td><td class="bl">${c || ''}</td></tr>`).join('')}</table>`;

// ---------- Contenido de los pasajes: la misma envolvente dibuja la onda y mueve los medidores ----------
const azar = n => { const s = Math.sin(n * 127.1 + 311.7) * 43758.5453; return s - Math.floor(s); };
const ONDAS = {
  bombo: { g: [0, 1.75, 2, 3.5], k: 7, a: 1 }, caja: { g: [1, 3], k: 5, a: .95 }, charles: { g: [0, .5, 1, 1.5, 2, 2.5, 3, 3.5], k: 11, a: .45 },
  tom: { g: [3, 3.25, 3.5], k: 5, a: .7, cada: 2 }, plato: { g: [0], k: .8, a: .6, cada: 2 }, perc: { g: [0, .75, 1.5, 2.25, 3, 3.5], k: 8, a: .5 },
  bajo: { g: [0, .5, 1.5, 2, 2.5, 3.5], k: 1.7, a: .75 }, guitarra: { g: [0, .5, 1, 1.75, 2, 2.5, 3, 3.75], k: 1.5, a: .68 },
};
function envolvente(r, b) {
  if (r.onda === 'voz') {
    const f = Math.floor(b / 4), l = b - f * 4, abre = l > .3 && l < 2.6 + azar(f + r.sem) * 1.2;
    if (!abre) return .02;
    const s = Math.floor(b * 2), q = b * 2 - s;
    return (.35 + .55 * azar(s + r.sem)) * Math.pow(Math.sin(Math.PI * lim(q * .9 + .08, 0, 1)), .6);
  }
  const o = ONDAS[r.onda]; if (!o) return .3;
  const c = Math.floor(b / 4), l = b - c * 4; let v = .015;
  if (o.cada && c % o.cada !== o.cada - 1 && !(r.onda === 'plato' && c % 2 === 0)) return v;
  for (let i = 0; i < o.g.length; i++) { const d = l - o.g[i]; if (d >= 0) v = Math.max(v, Math.exp(-d * o.k) * o.a * (.78 + .22 * azar(c * 9 + i + r.sem))); }
  return v;
}
const fundido = (r, b) => { const t = r.dur + r.bucle; let f = 1; if (r.fi && b < r.fi) f = b / r.fi; if (r.fo && b > t - r.fo) f = Math.min(f, (t - b) / r.fo); return Math.max(0, f); };
function nivelRegion(r, b) { // b relativo al inicio
  const l = r.off + (b % r.dur);
  if (r.tipo === 'audio') return envolvente(r, l) * fundido(r, b) * Math.pow(10, r.gan / 20);
  if (r.tipo === 'midi') { let v = 0; for (const n of r.notas) if (l >= n.b && l < n.b + n.d) v = Math.max(v, n.v / 127 * Math.exp(-(l - n.b) * .7)); return v * .8; }
  const s = Math.floor(l * 4), q = l * 4 - s; return Math.max(0, ...r.pat.filas.map(f => f.pasos[s % 16] / 127)) * Math.exp(-q * 1.6) * .75;
}
const haySolo = () => E.pistas.some(p => p.s);
function calla(p) { // silencio efectivo, propio o implícito
  const d = p.padre && buscaP(p.padre);
  if (p.m || d?.m) return true;
  return haySolo() && !p.s && !d?.s && !(p.tipo === 'pila' && hijas(p).some(h => h.s));
}
function valorAuto(p, b) {
  const a = p.auto; if (!a.length) return null;
  if (b <= a[0].b) return a[0].v;
  for (let i = 1; i < a.length; i++) if (b < a[i].b) { const q = a[i - 1], t = (b - q.b) / (a[i].b - q.b || 1); return q.v + (a[i].v - q.v) * Math.pow(t, Math.pow(2, q.c * 3)); }
  return a.at(-1).v;
}
const linADb = v => v <= 1e-4 ? -80 : 20 * Math.log10(v);

function dibujarRegion(cv, r, o = {}) {
  const w = o.w ?? (r.dur + r.bucle) * E.z, h = o.h ?? cv.clientHeight;
  if (w < 1 || h < 3) return;
  const d = Math.min((devicePixelRatio || 1) * Math.max(Z, .75), 12000 / w), g = cv.getContext('2d');
  cv.width = Math.max(1, w * d); cv.height = Math.max(1, h * d); g.scale(d, d);
  g.fillStyle = o.color || '#fff';
  const z = w / (r.dur + r.bucle), total = r.dur + r.bucle;
  if (r.tipo === 'audio') {
    const canales = h > 96 && !r.mono ? 2 : 1, ch = h / canales, amp = Math.pow(10, r.gan / 20) * (o.zoom ?? E.ondaZoom), p = 1 / d < 1 ? .5 : 1;
    for (let c = 0; c < canales; c++) {
      const m = ch * (c + .5);
      for (let x = 0; x < w; x += p) {
        const b = x / z, vuelta = Math.floor(b / r.dur + 1e-6), l = r.off + (b % r.dur);
        const e = envolvente(r, l) * fundido(r, b) * amp, n = .5 + .5 * azar(Math.floor(l * 97) * 1.7 + r.sem + c * 7);
        const y = Math.max(.5, Math.min(ch / 2 - 1, e * n * ch * .5));
        g.globalAlpha = vuelta ? .5 : 1; g.fillRect(x, m - y, p, y * (1.7 + .3 * azar(x + c)));
      }
    }
  } else if (r.tipo === 'midi') {
    if (!r.notas.length) return;
    let a = Math.min(...r.notas.map(n => n.n)), b = Math.max(...r.notas.map(n => n.n)); if (b - a < 12) { a -= (12 - b + a) / 2; b = a + 12; }
    const alto = lim(h / (b - a + 2), 1.4, 5);
    for (let k = 0; k * r.dur < total; k++) { g.globalAlpha = k ? .5 : 1; for (const n of r.notas) { const i = n.b - r.off, f = Math.min(i + n.d, r.dur, total - k * r.dur), s = Math.max(0, i); if (f > s) g.fillRect((k * r.dur + s) * z, 3 + (b - n.n) / (b - a) * (h - 8 - alto), Math.max(1.5, (f - s) * z - 1), alto); } }
  } else {
    const fs = r.pat.filas, fh = h / fs.length, pw = z / 4;
    for (let s = 0; s < total * 4; s++) fs.forEach((f, i) => { const v = f.pasos[(s + r.off * 4) % 16], t = lim(Math.min(pw, fh) * .55, 1.2, 9); g.globalAlpha = (v ? .45 + v / 230 : .13) * (s >= r.dur * 4 ? .6 : 1); g.fillRect(s * pw + 1, i * fh + (fh - t) / 2, Math.max(1, Math.min(pw - 1, t * 2)), t); });
  }
}
