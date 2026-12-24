// Menús de vidrio: abrir, submenús, teclado, parpadeo al elegir y cierre.
// Elemento: '-' | {titulo} | {buscar} | {t, k, ok, sub, marca, no, ico, punto}
const M = { capas: [], cierre: null, x0: 0, y0: 0, t0: 0, origen: null };

// ---- Vidrio líquido ----
// Implementación propia a partir de las fórmulas de assios/liquid-glass.md. Orden: desenfoque, saturación,
// refracción por ley de Snell (índice 1,5) con el rojo +10 % y el azul −10 %, tinte, velo blanco, ruido y brillo del canto.
// refr: refracción (0 a 1) · sat: saturación · os / cl: tinte de menús oscuros y claros · des: desenfoque en px · bri: brillo del canto
// «Como Logic» sale de medir capturas de Logic 13: deja pasar cerca del 40 % (oscuro) o del 36 % (claro) del fondo, sin avivar colores
const VIDRIOS = {
  'Like Logic': { refr: .07, sat: 1, velo: 0, os: [83, 83, 83, .6], cl: [206, 206, 206, .64], desOs: 10, desCl: 10, briOs: .28, briCl: .65 },
  'Clear, like WacOS': { refr: .6, sat: 1.8, velo: .05, os: [26, 26, 28, .42], cl: [250, 250, 252, .5], desOs: 5, desCl: 9, briOs: 1, briCl: 1 },
};
let VIDRIO = VIDRIOS['Like Logic'], nVidrio = 0;
const mapas = new Map(); // tamaño → { id, brillo }
const vaciarVidrio = () => { $('#filtros').replaceChildren(); mapas.clear(); };

/** Fuerza del desvío: t = 0 en el borde, 1 donde acaba la zona curva */
function fuerzaSnell(t) {
  const u = 1 - lim(t, 1e-3, 1), a = Math.atan(2.5 * u ** 3 / Math.max(1e-6, 1 - u ** 4) ** .75);
  return Math.min(1, Math.tan(a - Math.asin(Math.sin(a) / 1.5)) / 1.117);
}
/** Recorre los píxeles a menos de `zona` del borde: f(índice, profundidad, nx, ny) */
function recorrerCanto(w, h, radio, zona, f) {
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const px = x + .5 - w / 2, py = y + .5 - h / 2, qx = Math.abs(px) - (w / 2 - radio), qy = Math.abs(py) - (h / 2 - radio);
    if (qx < radio - zona && qy < radio - zona) { x = Math.max(x, w - zona - 1); continue; } // el centro no se tuerce
    const prof = radio - Math.hypot(Math.max(qx, 0), Math.max(qy, 0)) - Math.min(Math.max(qx, qy), 0);
    if (prof < -1 || prof >= zona) continue;
    let nx = 0, ny = 0;
    if (qx > 0 && qy > 0) { const l = Math.hypot(qx, qy); nx = qx / l; ny = qy / l; } else if (qx > qy) nx = 1; else ny = 1;
    f((y * w + x) * 4, prof, nx * Math.sign(px), ny * Math.sign(py));
  }
}
function imagenDe(w, h, pintar) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  const g = c.getContext('2d'), im = g.createImageData(w, h); pintar(im.data); g.putImageData(im, 0, 0);
  return c.toDataURL();
}
let ruidoURL;
const ruido = () => ruidoURL ||= imagenDe(128, 128, d => { for (let i = 0; i < d.length; i += 4) { d[i] = d[i + 1] = d[i + 2] = Math.random() * 255; d[i + 3] = 6; } }); // 2,5 %

function mapaVidrio(w, h, radio, bri = 1) { // medidas en px de pantalla, ya escaladas por Z
  const clave = `${w}x${h}r${radio.toFixed(1)}b${bri}`; let m = mapas.get(clave);
  if (m) return m;
  radio = Math.min(radio, w / 2, h / 2);
  const H = Math.min(w, h), zona = Math.round(lim(H * .25, 4 * Z, 20 * Z)), max = Math.min(H * .8, 60 * Z) * (.4 + VIDRIO.refr), esc = 2 * max + 2;
  const mapa = imagenDe(w, h, d => {
    for (let i = 0; i < d.length; i += 4) { d[i] = d[i + 1] = d[i + 2] = 128; d[i + 3] = 255; }
    recorrerCanto(w, h, radio, zona, (i, prof, nx, ny) => { const f = max * fuerzaSnell(prof / zona) / esc; d[i] = (.5 - nx * f) * 255; d[i + 1] = (.5 - ny * f) * 255; });
  });
  // Brillo del canto: hilo blanco en todo el borde, más vivo arriba a la izquierda y con reflejo en la esquina opuesta
  const p = Math.max(1, devicePixelRatio), W = Math.round(w * p), A = Math.round(h * p), banda = lim(H * .08, 2, 6) * p;
  const brillo = imagenDe(W, A, d => recorrerCanto(W, A, radio * p, Math.ceil(banda), (i, prof, nx, ny) => {
    const k = Math.max(0, prof), dg = -(nx + ny) * Math.SQRT1_2, luz = .3 + .5 * Math.max(0, dg) ** 2 + .28 * Math.max(0, -dg) ** 2 + .12 * ny * ny;
    d[i] = d[i + 1] = d[i + 2] = 255; d[i + 3] = 255 * Math.min(1, (.95 * Math.exp(-((k / p) ** 2) / .9) + .16 * Math.max(0, 1 - k / banda) ** 3) * luz * bri);
  }));
  const id = 'vidrio' + ++nVidrio;
  const canal = (c, k, fila) => `<feDisplacementMap in="s" in2="m" scale="${(esc * k).toFixed(2)}" xChannelSelector="R" yChannelSelector="G" result="d${c}"/><feColorMatrix in="d${c}" values="${fila}" result="${c}"/>`;
  $('#filtros').insertAdjacentHTML('beforeend', `<filter id="${id}" x="0" y="0" width="${w}" height="${h}" filterUnits="userSpaceOnUse" color-interpolation-filters="sRGB"><feColorMatrix in="SourceGraphic" type="saturate" values="${VIDRIO.sat}" result="s"/><feImage href="${mapa}" x="0" y="0" width="${w}" height="${h}" result="m" preserveAspectRatio="none"/>${canal('r', 1.1, '1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1 0')}${canal('g', 1, '0 0 0 0 0 0 1 0 0 0 0 0 0 0 0 0 0 0 1 0')}${canal('b', .9, '0 0 0 0 0 0 0 0 0 0 0 0 1 0 0 0 0 0 1 0')}<feBlend in="r" in2="g" mode="screen" result="rg"/><feBlend in="rg" in2="b" mode="screen"/></filter>`);
  if (mapas.size >= 40) vaciarViejo();
  mapas.set(clave, m = { id, brillo });
  return m;
}
function vaciarViejo() { const [k, v] = mapas.entries().next().value; mapas.delete(k); $('#' + v.id)?.remove(); }
/** Pone vidrio a un elemento ya colocado y con su tamaño final */
function ponerVidrio(el, claro, radio = 12) {
  const m = mapaVidrio(Math.round(el.offsetWidth * Z), Math.round(el.offsetHeight * Z), radio * Z, claro ? VIDRIO.briCl : VIDRIO.briOs), [r, g, b, a] = claro ? VIDRIO.cl : VIDRIO.os;
  el.style.backdropFilter = `blur(${(claro ? VIDRIO.desCl : VIDRIO.desOs) * Z}px) url(#${m.id})`;
  el.style.background = `url(${m.brillo}) 0 0 / 100% 100% no-repeat, url(${ruido()}), linear-gradient(rgba(255,255,255,${VIDRIO.velo}) 0 0), rgba(${r},${g},${b},${a})`;
}

function htmlItems(items) {
  const conMarca = items.some(i => i.marca !== undefined || i.punto), conIco = items.some(i => i.ico);
  return items.map((i, n) => {
    if (i === '-') return '<div class="msep"></div>';
    if (i.titulo) return `<div class="mtit">${esc(i.titulo)}</div>`;
    if (i.buscar) return `<label class="mbus">${ico('lupa')}<input type="text" placeholder="Search" aria-label="Search menu" spellcheck="false"></label>`;
    return `<div class="mi${i.no ? ' no' : ''}" role="menuitem" data-n="${n}"${i.no ? ' aria-disabled="true"' : ''}>${conMarca ? `<span class="mm">${i.marca ? ico('marca') : ''}</span>` : ''}${i.punto ? `<span class="mp" style="background:${i.punto}"></span>` : ''}${conIco ? `<span class="mic">${i.ico ? ico(i.ico) : ''}</span>` : ''}<span class="mt">${esc(i.t)}</span>${i.k ? `<kbd>${esc(i.k)}</kbd>` : ''}${i.sub ? ico('derecha', 'mfl') : ''}</div>`;
  }).join('');
}

function capa(items, { claro, nivel = 0, rapido, clase = '' }) {
  const el = document.createElement('div');
  el.className = `menu ${claro ? 'claro' : 'oscuro'} ${clase}`; el.setAttribute('role', 'menu');
  el.innerHTML = `<div class="mcont">${htmlItems(items)}</div>`;
  $('#capas').append(el);
  const c = { el, items, nivel, claro, act: null, sub: null, t: 0 };
  const inp = $('input', el);
  if (inp) {
    c.todos = items;
    inp.addEventListener('input', () => {
      const q = inp.value.trim().toLowerCase(); cerrarDesde(nivel + 1);
      const plano = l => l.filter(i => i !== '-').flatMap(i => i.sub ? plano(typeof i.sub === 'function' ? i.sub() : i.sub) : i.t ? [i] : []);
      const res = q ? plano(c.todos).filter((i, n, l) => i.t.toLowerCase().includes(q) && l.findIndex(o => o.t === i.t) === n) : c.todos.slice(c.todos.findIndex(i => i.buscar) + 1);
      c.items = [{ buscar: 1 }, ...(res.length ? res : [{ t: 'No Results', no: true }])];
      const lab = $('.mbus', el); while (lab.nextSibling) lab.nextSibling.remove();
      lab.insertAdjacentHTML('afterend', htmlItems(c.items).replace(/^<label[\s\S]*?<\/label>/, ''));
      c.act = null; if (q && res.length) activar(c, $('.mi:not(.no)', el), false);
      ponerVidrio(el, claro);
    });
    setTimeout(() => inp.focus(), 0);
  }
  el.addEventListener('pointermove', e => {
    const mi = e.target.closest('.mi'), dx = e.clientX - (c.px ?? e.clientX); c.px = e.clientX;
    if (mi === c.act) return;
    // Trayecto hacia el submenú abierto: no se cierra al rozar otras filas
    const haciaSub = c.sub && (c.subIzq ? dx < 0 : dx > 0) && Math.abs(e.movementY) < Math.abs(dx) * 2.2;
    clearTimeout(c.t);
    if (haciaSub) c.t = setTimeout(() => activar(c, el.matches(':hover') ? $('.mi:hover', el) : c.act), 260);
    else activar(c, mi);
  });
  el.addEventListener('pointerleave', () => { clearTimeout(c.t); if (!c.sub) activar(c, null); });
  el.addEventListener('pointerup', e => {
    const mi = e.target.closest('.mi'); if (!mi || mi.classList.contains('no')) return;
    if (performance.now() - M.t0 < 280 && Math.hypot(e.clientX - M.x0, e.clientY - M.y0) < 5) return; // es el clic que lo abrió
    elegir(c, mi);
  });
  M.capas.push(c);
  if (!rapido) requestAnimationFrame(() => 0);
  return c;
}

function activar(c, mi, conSub = true) {
  if (mi?.classList.contains('no')) mi = null;
  c.act?.classList.remove('act', 'camino'); c.act = mi;
  clearTimeout(c.ts);
  if (!mi) { c.ts = setTimeout(() => cerrarDesde(c.nivel + 1), 160); return; }
  mi.classList.add('act');
  // El camino hasta aquí queda en gris; solo el último va en azul
  M.capas.slice(0, c.nivel).forEach(p => p.act?.classList.add('camino')); mi.classList.remove('camino');
  const it = c.items[+mi.dataset.n];
  if (conSub && it?.sub) c.ts = setTimeout(() => abrirSub(c, mi, it), c.sub ? 60 : 110);
  else c.ts = setTimeout(() => cerrarDesde(c.nivel + 1), c.sub ? 90 : 0);
}
function abrirSub(c, mi, it) {
  if (c.sub === mi) return;
  cerrarDesde(c.nivel + 1);
  const s = capa(typeof it.sub === 'function' ? it.sub() : it.sub, { claro: c.claro, nivel: c.nivel + 1 }), r = mi.getBoundingClientRect(), m = c.el.getBoundingClientRect();
  c.sub = mi; c.subIzq = m.right / Z + s.el.offsetWidth - 5 > innerWidth / Z - 4;
  colocar(s.el, c.subIzq ? m.left / Z - s.el.offsetWidth + 5 : m.right / Z - 5, r.top / Z - 5);
  ponerVidrio(s.el, c.claro);
  s.el.style.transformOrigin = c.subIzq ? 'right top' : 'left top';
  anima(s.el, [{ opacity: 0, transform: `translateX(${c.subIzq ? 6 : -6}px)` }, { opacity: 1, transform: 'none' }], 130, SALIDA);
}
function colocar(el, x, y) {
  const W = innerWidth / Z, H = innerHeight / Z;
  el.style.left = lim(x, 4, Math.max(4, W - el.offsetWidth - 4)) + 'px'; el.style.top = lim(y, 4, Math.max(4, H - el.offsetHeight - 4)) + 'px';
}
function cerrarDesde(n) {
  while (M.capas.length > n) { const c = M.capas.pop(); clearTimeout(c.t); clearTimeout(c.ts); salir(c.el, [{ opacity: 1 }, { opacity: 0 }], 110, 'ease-out'); c.el.style.pointerEvents = 'none'; }
  if (M.capas[n - 1]) M.capas[n - 1].sub = null;
}
function cerrarMenus(rapido) {
  if (!M.capas.length) return;
  for (const c of M.capas) { clearTimeout(c.t); clearTimeout(c.ts); c.el.style.pointerEvents = 'none'; rapido ? c.el.remove() : salir(c.el, [{ opacity: 1 }, { opacity: 0 }], 170, 'ease-out'); }
  M.capas = []; M.origen?.classList.remove('abierto'); M.origen = null;
  const f = M.cierre; M.cierre = null; f?.();
}
function elegir(c, mi) {
  const it = c.items[+mi.dataset.n]; if (!it || it.no) return;
  if (it.sub) return abrirSub(c, mi, it);
  activar(c, mi, false); M.capas.forEach(k => { k.el.style.pointerEvents = 'none'; clearTimeout(k.ts); clearTimeout(k.t); });
  // Parpadeo de confirmación: apagado y encendido, y después el menú se desvanece
  const p = REDUCIDO.matches ? 0 : 55 * LENTO;
  mi.classList.remove('act');
  setTimeout(() => { mi.classList.add('act'); setTimeout(() => { cerrarMenus(); it.ok ? it.ok() : noEsta(it.t); }, p); }, p);
}

/** Abre un menú. ancla: elemento bajo el que se despliega; sobre: alinea la opción marcada con el ancla */
function abrirMenu(items, { x, y, ancla, claro, sobre, e, rapido, cierre, clase } = {}) {
  const reabrir = ancla && M.origen === ancla; cerrarMenus(true); if (reabrir) return;
  quitarPista();
  M.t0 = performance.now(); M.x0 = e?.clientX ?? -99; M.y0 = e?.clientY ?? -99;
  const c = capa(items, { claro, rapido, clase }); M.cierre = cierre; M.origen = ancla || null; ancla?.classList.add('abierto');
  let ox = '0%', oy = '0%';
  if (ancla) {
    const r = ancla.getBoundingClientRect(); x = r.left / Z; y = r.bottom / Z + 4;
    if (sobre) { const k = items.findIndex(i => i.marca), mi = $(`.mi[data-n="${k}"]`, c.el); c.el.style.minWidth = r.width / Z + 14 + 'px'; x -= 14; if (mi) { y = r.top / Z - mi.offsetTop + (r.height / Z - mi.offsetHeight) / 2; oy = mi.offsetTop + 10 + 'px'; } }
    else if (y + c.el.offsetHeight > innerHeight / Z - 4) { y = r.top / Z - c.el.offsetHeight - 4; oy = '100%'; }
  } else { x /= Z; y /= Z; if (x + c.el.offsetWidth > innerWidth / Z) { x -= c.el.offsetWidth; ox = '100%'; } if (y + c.el.offsetHeight > innerHeight / Z) oy = '100%'; }
  colocar(c.el, x, y); ponerVidrio(c.el, claro);
  c.el.style.transformOrigin = `${ox} ${oy}`;
  if (!rapido) anima(c.el, [{ opacity: 0, transform: 'scale(.965)' }, { opacity: 1, transform: 'none' }], 140, SALIDA);
  return c;
}
/** Menú de valores: items de texto con una marca en el actual */
const menuValores = (ancla, e, ops, act, f) => abrirMenu(ops.map(o => o === '-' ? '-' : { t: o, marca: o === act, ok: () => f(o) }), { ancla, sobre: true, e });

addEventListener('pointerdown', e => { if (M.capas.length && !e.target.closest('.menu') && !(M.origen && M.origen.contains(e.target))) { cerrarMenus(); if (!e.target.closest('[data-pd],[data-ac],.carril')) e.stopPropagation(); } }, true);
addEventListener('blur', () => cerrarMenus());
addEventListener('pointerup', e => { // pulsar, arrastrar fuera y soltar cierra
  if (M.capas.length && !e.target.closest?.('.menu') && performance.now() - M.t0 > 400 && Math.hypot(e.clientX - M.x0, e.clientY - M.y0) > 6 && !(M.origen && M.origen.contains(e.target))) cerrarMenus();
});
function teclaMenu(e) {
  if (!M.capas.length) return false;
  let c = M.capas.at(-1); if (!c.act && M.capas.length > 1) c = M.capas.at(-2);
  const fs = $$('.mi:not(.no)', c.el), k = fs.indexOf(c.act), it = c.act && c.items[+c.act.dataset.n], escribe = document.activeElement?.closest('.mbus');
  switch (e.key) {
    case 'Escape': cerrarMenus(); break;
    case 'ArrowDown': activar(c, fs[(k + 1) % fs.length], false); c.act.scrollIntoView({ block: 'nearest' }); break;
    case 'ArrowUp': activar(c, fs[(k - 1 + fs.length) % fs.length], false); c.act.scrollIntoView({ block: 'nearest' }); break;
    case 'ArrowRight': if (it?.sub) { abrirSub(c, c.act, it); const s = M.capas.at(-1); activar(s, $('.mi:not(.no)', s.el), false); } else if (M.origen?.dataset.menu) moverMenuBarra(1); break;
    case 'ArrowLeft': if (c.nivel) { cerrarDesde(c.nivel); } else if (M.origen?.dataset.menu) moverMenuBarra(-1); break;
    case 'Enter': if (c.act) elegir(c, c.act); break;
    default: {
      if (escribe) return true; // el buscador recibe la tecla
      if (c.el.classList.contains('herr')) { const n = c.items.findIndex(i => i.tecla === e.key.toUpperCase()); if (n >= 0) elegir(c, $(`.mi[data-n="${n}"]`, c.el)); }
      else if (e.key.length === 1) { const f = fs.find(m => $('.mt', m).textContent.toLowerCase().startsWith(e.key.toLowerCase())); if (f) activar(c, f, false); }
    }
  }
  e.preventDefault(); return true;
}

// ---------- Pistas flotantes y ayuda rápida (atributo data-ay="Título|Explicación|Tecla") ----------
let pistaEl, pistaT, pistaCal = 0;
function quitarPista() { clearTimeout(pistaT); if (pistaEl) { salir(pistaEl, [{ opacity: 1 }, { opacity: 0 }], 90, 'ease-in'); pistaEl = null; pistaCal = performance.now(); } }
addEventListener('pointerover', e => {
  const el = e.target.closest?.('[data-ay]'); quitarPista();
  if (!el || M.capas.length || document.body.classList.contains('arrastrando')) return;
  const [t, d, k] = el.dataset.ay.split('|');
  const q = $('#ayudaRapida .qh'); if (q && E.ayuda) { q.innerHTML = `<b>${esc(t)}</b><p>${esc(d || '')}</p>${k ? `<kbd>${esc(k)}</kbd>` : ''}`; return; }
  // Si acabas de ver otra, la siguiente sale al momento
  pistaT = setTimeout(() => {
    pistaEl = document.createElement('div'); pistaEl.className = 'tip'; pistaEl.innerHTML = `${esc(t)}${k ? `<kbd>${esc(k)}</kbd>` : ''}`; $('#capas').append(pistaEl);
    const r = el.getBoundingClientRect(); colocar(pistaEl, (r.left + r.width / 2) / Z - pistaEl.offsetWidth / 2, r.bottom / Z + 7);
    anima(pistaEl, [{ opacity: 0, transform: 'translateY(-3px)' }, { opacity: 1, transform: 'none' }], 120, 'ease-out');
  }, performance.now() - pistaCal < 350 ? 40 : 750);
});
addEventListener('pointerdown', quitarPista, true);
