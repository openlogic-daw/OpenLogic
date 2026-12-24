// Zona de pistas: cabeceras, pasajes, herramientas, marquee y automatización.
const AC = {}, PD = {}, CX = {}, DC = {};   // clic, pulsar, menú contextual y doble clic por data-*

const varsColor = c => { const k = COLORES[c] || { c, cl: c, ci: c, cn: '#fff' }; return `--c:${k.c};--cl:${k.cl};--ci:${k.ci};--cn:${k.cn}`; };
const numP = p => E.pistas.indexOf(p) + 1;
const modoFila = () => E.fh < 32 ? 'min' : E.fh >= 110 ? 'dos alta' : E.fh >= 54 || E.hw < 430 ? 'dos' : 'una';
const tono = p => COLORES[p.color] || COLORES.cian;

// ---------- Dibujo ----------
function cabHTML(p) {
  const pila = p.tipo === 'pila', imp = calla(p) && !p.m;
  return `<div class="cab${E.selP.has(p.id) ? ' sel' : ''}${p.padre ? ' hija' : ''}" data-pd="cab" data-cx="pista" data-id="${p.id}">
    <div class="cnum">${numP(p)}</div>
    <button class="cfle${p.abierta ? ' ab' : ''}" ${pila ? `data-ac="pila" data-ay="Track Stack disclosure|Shows or hides the subtracks."` : 'hidden'}>${ico('derecha')}</button>
    <div class="cico${pila ? ' pila' : ''}">${ico(p.icono)}</div>
    <div class="cbot"><span class="par"><button class="bm${p.m ? ' on' : ''}${imp ? ' imp' : ''}" data-ac="m" data-ay="Mute|Silences the track.|M">M</button><button class="bs${p.s ? ' on' : ''}" data-ac="s" data-ay="Solo|Solos the track. The Mute buttons of all other tracks flash.|S">S</button></span>
    <span class="par"><button class="br${p.r ? ' on' : ''}${E.grabando?.p === p.id ? ' vivo' : ''}" data-ac="r" data-ay="Record Enable|Arms the track for recording.">R</button><button class="bi${p.i ? ' on' : ''}" data-ac="i" data-ay="Input Monitoring|Lets you hear incoming audio.">I</button></span>
    ${E.auto ? '<span class="par"><button class="ba on">Track</button></span>' : ''}</div>
    <div class="cnom" data-dc="renombrar">${esc(p.nombre)}</div>
    <div class="cvol" data-pd="volH" data-dc="vol0" data-vol="${p.id}" style="--v:${dbAPos(p.vol)}" data-ay="Volume|Drag to change the volume. Double-click to reset it to 0 dB."><i class="cmed" data-med="${p.id}"></i><b></b></div>
    <div class="cpan">${perillaHTML('pan', p)}</div>
    ${E.auto ? `<div class="caut"><button class="amodo${p.auto.length ? ' esc' : ''}" data-ac="modoAuto">${p.modo}</button><span class="apar">Volume</span><span class="aval" data-aval="${p.id}">${dbTxt(posADb(valorAuto(p, E.pos) ?? dbAPos(p.vol)))} dB</span></div>` : ''}
  </div>`;
}
const marcaTipo = r => r.tipo === 'audio' ? ico(r.mono ? 'mono' : 'estereo', 'rst') : r.bucle ? ico('ciclo', 'rst') : '';
function regHTML(r, p) {
  const muda = r.muda || calla(p), t = r.dur + r.bucle;
  let ms = ''; if (r.bucle) for (let k = 1; k * r.dur < t - .01; k++) ms += `<i class="muesca" style="--k:${k * r.dur}"></i>`;
  const f = r.fi || r.fo ? `<svg class="fun" viewBox="0 0 ${t} 1" preserveAspectRatio="none"><path d="M0 0V1L${r.fi} 0zM${t} 0V1L${t - r.fo} 0z"/></svg>` : '';
  return `<div class="reg${E.selR.has(r.id) ? ' sel' : ''}${muda ? ' muda' : ''}${r.graba ? ' graba' : ''}${E.ed === r.id ? ' editando' : ''}" data-reg="${r.id}" data-flip="${r.id}" style="--i:${r.ini};--d:${t}"><div class="rt"><span>${r.graba ? '*' : ''}${esc(r.nombre)}${marcaTipo(r)}</span></div><canvas></canvas>${f}${ms}</div>`;
}
function resumenHTML(p) {
  const rs = hijas(p).flatMap(h => h.regiones); if (!rs.length) return '';
  const cor = rs.map(r => [r.ini, finR(r)]).sort((a, b) => a[0] - b[0]), s = [];
  for (const [a, b] of cor) { const u = s.at(-1); if (u && a <= u[1]) u[1] = Math.max(u[1], b); else s.push([a, b]); }
  return s.map(([a, b]) => `<div class="reg resumen" style="--i:${a};--d:${b - a}"><div class="rt"><span>*${esc(p.nombre)}</span></div><canvas data-res="${p.id}" data-a="${a}" data-b="${b}"></canvas></div>`).join('');
}
const yAuto = v => .1 + (1 - v) * .8;
function autoHTML(p) {
  const a = p.auto, v0 = a.length ? a[0].v : dbAPos(p.vol); let d = `M0 ${yAuto(v0)}`;
  a.forEach((q, i) => { if (!i) d += `L${q.b} ${yAuto(q.v)}`; else { const o = a[i - 1], n = q.c ? 20 : 1; for (let k = 1; k <= n; k++) { const t = k / n; d += `L${(o.b + (q.b - o.b) * t).toFixed(3)} ${yAuto(o.v + (q.v - o.v) * t ** (2 ** (q.c * 3))).toFixed(4)}`; } } });
  const u = a.length ? a.at(-1).v : v0; d += `L${E.total} ${yAuto(u)}`;
  return `<svg viewBox="0 0 ${E.total} 1" preserveAspectRatio="none"><path class="ar" d="${d}V1H0z"/><path class="al" d="${d}"/><path class="ah" d="${d}"/></svg>` +
    a.map((q, i) => `<i class="ap" data-ap="${i}" style="--i:${q.b};top:${yAuto(q.v) * 100}%"></i>`).join('');
}
function filaHTML(p) {
  const oculta = p.padre && !buscaP(p.padre)?.abierta, pila = p.tipo === 'pila', madre = p.padre && buscaP(p.padre);
  return `<div class="fila${oculta ? ' plegada' : ''}${pila ? ' pilaf' : ''}${pila && p.abierta ? ' abierta' : ''}${madre ? ' hijaf' : ''}${p.padre && hijas(madre).at(-1) === p ? ' ultima' : ''}${E.selP.has(p.id) ? ' fsel' : ''}" data-fila="${p.id}" data-flip="f${p.id}" style="${varsColor(p.color)}${madre ? ';--cm:' + tono(madre).c : pila ? ';--cm:' + tono(p).c : ''}">${cabHTML(p)}
  <div class="carril">${pila ? (p.abierta ? `<div class="pnom">${esc(p.nombre)}</div>` : resumenHTML(p)) : p.regiones.map(r => regHTML(r, p)).join('')}${E.auto && !pila ? `<div class="auto${p.auto.length ? '' : ' plana'}">${autoHTML(p)}</div>` : ''}</div></div>`;
}
function renderPistas() {
  $('#filas').innerHTML = E.pistas.map(filaHTML).join('');
  $('#pistas').dataset.modo = modoFila(); $('#pistas').classList.toggle('conAuto', E.auto);
  $('#pistas').classList.toggle('conSolo', haySolo()); document.body.classList.toggle('hay-solo', haySolo());
  $('#bSolo').classList.toggle('on', haySolo());
  dibujarTodo(); medidores = null; pintarMarquee();
}
function dibujarTodo() {
  for (const el of $$('#filas .reg[data-reg]')) pintarReg(el);
  for (const cv of $$('#filas canvas[data-res]')) {
    if (!cv.clientHeight) continue;
    const a = +cv.dataset.a, b = +cv.dataset.b, w = (b - a) * E.z, h = cv.clientHeight, p = buscaP(cv.dataset.res), g = cv.getContext('2d');
    cv.width = Math.min(w, 8000); cv.height = h; g.scale(cv.width / w, 1); g.fillStyle = tono(p).cn; g.globalAlpha = .8;
    const hs = hijas(p); hs.forEach((q, i) => q.regiones.forEach(r => g.fillRect((r.ini - a) * E.z + 1, (i + .25) * h / hs.length, (r.dur + r.bucle) * E.z - 2, Math.max(1, h / hs.length * .4))));
  }
}
function pintarReg(el) {
  const [r, p] = buscaR(el.dataset.reg), cv = $('canvas', el); if (!r || !cv.clientHeight) return;
  const m = el.classList.contains('muda');
  dibujarRegion(cv, r, { h: cv.clientHeight, color: r.graba ? '#ffd0cc' : m ? '#a5a5a5' : tono(p).cn });
}
function refrescarReg(r, p) { // redibuja un solo pasaje mientras se edita
  const el = $(`#filas [data-reg="${r.id}"]`); if (!el) return;
  const t = document.createElement('template'); t.innerHTML = regHTML(r, p); const n = t.content.firstElementChild; el.replaceWith(n); pintarReg(n); return n;
}

// ---------- Selección ----------
function selPista(id, e = {}) {
  if (e.shiftKey && E.selP.size) {
    const vs = visibles().map(p => p.id), a = vs.indexOf([...E.selP][0]), b = vs.indexOf(id);
    if (a >= 0 && b >= 0) E.selP = new Set([vs[a], ...vs.slice(Math.min(a, b), Math.max(a, b) + 1)]);
  } else if (e.ctrlKey) { E.selP.has(id) && E.selP.size > 1 ? E.selP.delete(id) : E.selP.add(id); }
  else E.selP = new Set([id]);
  for (const f of $$('#filas .fila')) { const s = E.selP.has(f.dataset.fila); f.classList.toggle('fsel', s); f.firstElementChild.classList.toggle('sel', s); }
  for (const c of $$('#mezclador .canal')) c.classList.toggle('sel', E.selP.has(c.dataset.id));
  renderInspector(); if (E.inferior === 'smart') renderSmart();
}
function selReg(ids, suma) {
  if (!suma) E.selR = new Set(); for (const i of ids) E.selR.add(i);
  pintarSel();
}
function pintarSel() { for (const r of $$('#filas [data-reg]')) r.classList.toggle('sel', E.selR.has(r.dataset.reg)); renderInspector(); if (E.derecha === 'listas') renderDerecha(); }
const regsSel = () => E.pistas.flatMap(p => p.regiones.filter(r => E.selR.has(r.id)).map(r => [r, p]));

// ---------- Operaciones sobre pasajes ----------
const clona = (r, x = {}) => ({ ...JSON.parse(JSON.stringify(r)), id: uid(), ...x });
function materializar(r, p) {
  const s = [r], t = r.dur + r.bucle; if (!r.bucle) return s;
  for (let k = 1; k * r.dur < t - 1e-3; k++) { const c = clona(r, { ini: r.ini + k * r.dur, dur: Math.min(r.dur, t - k * r.dur), bucle: 0, fi: 0 }); p.regiones.push(c); s.push(c); }
  r.bucle = 0; r.fo = 0; return s;
}
function partir(r, p, b) { // devuelve la parte derecha
  if (b <= r.ini + 1e-3 || b >= finR(r) - 1e-3) return null;
  if (r.bucle) { const s = materializar(r, p).find(x => b > x.ini + 1e-3 && b < finR(x) - 1e-3); if (!s) return null; r = s; }
  const d = b - r.ini, n = clona(r, { ini: b, dur: r.dur - d, off: r.off + d, fi: 0, nombre: r.nombre.replace(/\.\d+$/, '') + '.' + (p.regiones.length) });
  r.dur = d; r.fo = 0; p.regiones.push(n); return n;
}
function dividirEn(b, ids = E.selR) {
  let rs = regsSel(); if (!ids.size) rs = [...E.selP].flatMap(i => (buscaP(i)?.regiones || []).map(r => [r, buscaP(i)]));
  rs = rs.filter(([r]) => b > r.ini && b < finR(r)); if (!rs.length) return aviso('No region under the playhead');
  guardar(); conFlip(() => { rs.forEach(([r, p]) => { const n = partir(r, p, b); if (n && E.selR.has(r.id)) E.selR.add(n.id); }); renderPistas(); renderInspector(); }, { pop: false });
}
function borrarSel() {
  if (E.marq) { guardar(); const ids = cortarMarquee(); quitarRegs(ids); return; }
  if (!E.selR.size) return;
  guardar(); quitarRegs([...E.selR]);
}
function quitarRegs(ids) {
  // Si el corte acaba de dividir pasajes hay que dibujarlos antes, para que el trozo se desvanezca desde su sitio
  renderPistas(); const s = new Set(ids);
  conFlip(() => { E.pistas.forEach(p => p.regiones = p.regiones.filter(r => !s.has(r.id))); E.marq = null; limpiarSel(); renderPistas(); renderInspector(); if (E.inferior === 'editor') renderEditor(); });
}
function repetirSel() {
  const rs = regsSel(); if (!rs.length) return aviso('Select a region to repeat it');
  guardar(); const a = Math.min(...rs.map(([r]) => r.ini)), b = Math.max(...rs.map(([r]) => finR(r)));
  conFlip(() => { E.selR = new Set(rs.map(([r, p]) => { const c = clona(r, { ini: r.ini + b - a }); p.regiones.push(c); return c.id; })); aplicarSolape(E.selR); renderPistas(); renderInspector(); });
}
function unirSel() {
  const g = new Map(); regsSel().forEach(([r, p]) => g.set(p, [...(g.get(p) || []), r]));
  const ok = [...g].filter(([, rs]) => rs.length > 1); if (!ok.length) return aviso('Select two or more regions on the same track');
  guardar(); conFlip(() => {
    for (const [p, rs] of ok) {
      const todo = rs.flatMap(r => materializar(r, p)).sort((a, b) => a.ini - b.ini), q = todo[0], fin = Math.max(...todo.map(finR));
      if (q.tipo === 'midi') q.notas = todo.flatMap(r => r.notas.filter(n => n.b >= r.off - .01 && n.b < r.off + r.dur).map(n => ({ ...n, id: uid(), b: n.b - r.off + r.ini - q.ini })));
      if (q.tipo === 'midi') q.off = 0;
      q.dur = q.max = fin - q.ini; q.fo = todo.at(-1).fo; const s = new Set(todo.slice(1)); p.regiones = p.regiones.filter(r => !s.has(r));
    }
    limpiarSel(); renderPistas(); renderInspector();
  }, { pop: false });
}
function silenciarSel() {
  const rs = regsSel(); if (!rs.length) { const ps = [...E.selP].map(buscaP).filter(Boolean), v = !ps[0]?.m; ps.forEach(p => p.m = v); return refrescarEstados(); }
  guardar(); const v = !rs[0][0].muda; rs.forEach(([r]) => r.muda = v); renderPistas(); renderInspector();
}
function alCabezal() {
  const rs = regsSel(); if (!rs.length) return aviso('Select a region to move it');
  guardar(); const a = Math.min(...rs.map(([r]) => r.ini)); conFlip(() => { rs.forEach(([r]) => r.ini += E.pos - a); aplicarSolape(E.selR); renderPistas(); });
}
function desplazar(d) {
  const rs = regsSel(); if (!rs.length) return; const k = Math.max(d, -Math.min(...rs.map(([r]) => r.ini)));
  guardar(); conFlip(() => { rs.forEach(([r]) => r.ini += k); renderPistas(); });
}
// Modo de arrastre: qué pasa con lo que queda debajo
function aplicarSolape(ids) {
  if (E.arrastre === 'Overlap') return;
  for (const p of E.pistas) for (const m of p.regiones.filter(r => ids.has(r.id))) for (const o of [...p.regiones]) {
    if (ids.has(o.id) || o === m || o.ini >= finR(m) - 1e-3 || finR(o) <= m.ini + 1e-3) continue;
    if (E.arrastre === 'X-Fade' && m.tipo === 'audio') {
      if (o.ini < m.ini && finR(o) < finR(m)) { o.fo = m.fi = finR(o) - m.ini; continue; }
      if (o.ini > m.ini && finR(o) > finR(m)) { m.fo = o.fi = finR(m) - o.ini; continue; }
    }
    if (o.bucle) { materializar(o, p); return aplicarSolape(ids); }
    if (o.ini >= m.ini && finR(o) <= finR(m)) p.regiones = p.regiones.filter(x => x !== o);
    else if (o.ini < m.ini && finR(o) > finR(m)) { partir(o, p, finR(m)); o.dur = m.ini - o.ini; }
    else if (o.ini < m.ini) { o.dur = m.ini - o.ini; o.fo = 0; }
    else { const d = finR(m) - o.ini; o.ini += d; o.off += d; o.dur -= d; o.fi = 0; }
  }
}

// ---------- Coordenadas ----------
const cont = () => $('#contenido').getBoundingClientRect();
const beatDe = e => (e.clientX - cont().left) / Z / E.z - E.hw / E.z;
const yDe = e => (e.clientY - cont().top) / Z;
function filaEn(y) { const fs = $$('#filas .fila').filter(f => f.offsetHeight > 2); return fs.find(f => y >= f.offsetTop && y < f.offsetTop + f.offsetHeight) || (y < fs[0]?.offsetTop ? fs[0] : null); }
function autoScroll(e) { // al acercarse a los bordes la vista avanza sola
  const l = $('#lienzo'), r = l.getBoundingClientRect(), x = e.clientX;
  if (x > r.right - 36 * Z) l.scrollLeft += 14; else if (x < r.left + (E.hw + 24) * Z && x > r.left) l.scrollLeft -= 14;
}

// ---------- Pulsar en un carril ----------
const herrActiva = e => (e?.ctrlKey ?? E.ctrl) ? E.her2 : E.her1;
function zona(el, e) { // borde derecho: arriba bucle, abajo recortar
  const r = el.getBoundingClientRect(), x = (e.clientX - r.left) / Z, w = r.width / Z, b = Math.min(9, w / 4), alto = (e.clientY - r.top) / r.height;
  if (x > w - b) return alto < .5 ? 'bucle' : 'der'; if (x < b && alto >= .5) return 'izq'; return 'cuerpo';
}
function pulsarCarril(e) {
  if (e.button) return;
  E.foco = 'pistas'; pintarFoco();
  const h = herrActiva(e), el = e.target.closest('.reg[data-reg]'), [r, p] = el ? buscaR(el.dataset.reg) : [], b = beatDe(e), fila = e.target.closest('.fila'), pf = fila && buscaP(fila.dataset.fila);
  if (E.auto && e.target.closest('.auto')) return pulsarAuto(e, pf, h);
  if (E.marq && h === 'puntero' && r && b > E.marq.a && b < E.marq.b && E.marq.ids.has(p.id)) { // el trozo elegido se separa y se mueve solo
    guardar(); const ids = cortarMarquee(); if (ids.length) { E.marq = null; renderPistas(); E.selR = new Set(ids); pintarSel(); const [r2] = buscaR(ids.find(i => { const [x, q] = buscaR(i); return q === p && b >= x.ini && b <= finR(x); }) || ids[0]); return moverRegs(e, r2, true); }
  }
  if (h !== 'marquee' && E.marq) { E.marq = null; pintarMarquee(); }
  const guardado = f => { guardar(); f(); };
  switch (h) {
    case 'marquee': return trazarMarquee(e);
    case 'lupa': return trazarRect(e, (a, c) => { if (c - a < .3) return verTodo(); encuadrar(a, c); });
    case 'lapiz': if (r) break; if (!pf || pf.tipo === 'pila') return; return crearPasaje(e, pf, b);
    case 'borrador': if (r) { selReg([r.id]); borrarSel(); } return;
    case 'tijeras': if (r) guardado(() => { selReg([r.id]); conFlip(() => { const n = partir(r, p, ajustar(b)); if (n) E.selR.add(n.id); renderPistas(); }, { pop: false }); }); return;
    case 'texto': if (r) renombrar(el.querySelector('.rt span'), r.nombre, v => { guardar(); r.nombre = v; renderPistas(); renderInspector(); }); return;
    case 'unir': if (r) { selReg([r.id], true); if (E.selR.size > 1) unirSel(); } return;
    case 'letraM': if (r) { selReg([r.id]); silenciarSel(); } return;
    case 'letraS': if (pf) { pf.s = !pf.s; refrescarEstados(); } return;
    case 'fundido': if (r?.tipo === 'audio') return hacerFundido(e, r, p, b); return;
    case 'ganancia': if (r?.tipo === 'audio') return hacerGanancia(e, r, p, el); return;
  }
  if (!r) { // vacío: seleccionar con rectángulo
    const suma = e.shiftKey, antes = new Set(suma ? E.selR : []); if (!suma) selReg([]); if (pf) selPista(pf.id);
    return trazarRect(e, null, (a, c, ids) => { E.selR = new Set(antes); for (const i of ids) buscaP(i).regiones.forEach(q => { if (q.ini < c && finR(q) > a) E.selR.add(q.id); }); for (const x of $$('#filas [data-reg]')) x.classList.toggle('sel', E.selR.has(x.dataset.reg)); }, () => pintarSel());
  }
  const z = zona(el, e);
  if (e.shiftKey) { E.selR.has(r.id) ? E.selR.delete(r.id) : E.selR.add(r.id); return pintarSel(); }
  if (!E.selR.has(r.id)) selReg([r.id]); if (!E.selP.has(p.id)) selPista(p.id);
  if (z === 'cuerpo') return moverRegs(e, r);
  recortar(e, r, p, z);
}

function moverRegs(e, r, yaGuardado) {
  const lista = regsSel(), b0 = beatDe(e), filas = visibles().filter(p => p.tipo !== 'pila'), minIni = Math.min(...lista.map(([x]) => x.ini));
  const i0 = lista.map(([, p]) => filas.indexOf(p)), base = filas.indexOf(buscaR(r.id)[1]);
  let gs = null, guias, db = 0, df = 0, copia = false;
  arrastrar(e, {
    umbral: 4, cursor: 'grabbing',
    mover: (dx, dy, ev) => {
      if (!gs) { // despega: el original queda atenuado y la copia sigue al cursor
        gs = lista.map(([x, p]) => {
          const el = $(`#filas [data-reg="${x.id}"]`), g = el.cloneNode(true), f = el.closest('.fila'); g.removeAttribute('data-reg'); g.removeAttribute('data-flip'); g.classList.add('vuela'); g.style.cssText += ';' + varsColor(p.color);
          g.style.top = f.offsetTop + 'px'; g.style.height = E.fh - 2 + 'px'; $('#contenido').append(g); const c = $('canvas', el); if (c?.width) $('canvas', g).getContext('2d').drawImage(c, 0, 0);
          el.classList.add('origen'); return { g, el, f, top: f.offsetTop };
        });
        guias = [0, 1].map(() => { const l = document.createElement('i'); l.className = 'guia'; $('#contenido').append(l); anima(l, [{ opacity: 0 }, { opacity: 1 }], 120, 'ease-out'); return l; });
      }
      if (ev.target) autoScroll(ev);
      copia = !!ev.altKey; document.body.classList.toggle('copiando', copia);
      db = Math.max(-minIni, ajustar(r.ini + beatDe(ev) - b0) - r.ini);
      const f = filaEn(yDe(ev)), pf = f && buscaP(f.dataset.fila), d = pf ? filas.indexOf(pf) - base : df;
      if (pf && pf.tipo !== 'pila' && lista.every(([, p], k) => { const q = filas[i0[k] + d]; return q && q.tipo === p.tipo; })) df = d;
      gs.forEach((o, k) => { const q = $(`#filas [data-fila="${filas[i0[k] + df].id}"]`); o.g.style.transform = `translate(${db * E.z}px,${q.offsetTop - o.top}px)`; o.el.classList.toggle('origen', !copia); });
      guias[0].style.setProperty('--i', r.ini + db); guias[1].style.setProperty('--i', finR(r) + db);
      const q = gs[lista.findIndex(([x]) => x === r)].g.getBoundingClientRect(), des = filas[base + df];
      burbuja(filasB(copia ? 'Copy Region:' : 'Move Region:', [['Position:', posTxt(r.ini + db), difTxt(db), 1], ['Length:', posTxt(r.dur + r.bucle, true)], ['Track:', `${numP(des)} ${esc(des.nombre)}`]]), Math.max(q.left, $('#lienzo').getBoundingClientRect().left + E.hw * Z), q.bottom + 9 * Z);
    },
    cancelar: () => { // Esc: vuelve a su sitio
      document.body.classList.remove('copiando'); sinBurbuja(); if (!gs) return;
      guias.forEach(g => g.remove()); gs.forEach(o => { const a = anima(o.g, [{ transform: o.g.style.transform }, { transform: 'none' }], 240, SALIDA, { fill: 'forwards' }); setTimeout(() => { o.g.remove(); o.el.classList.remove('origen'); }, 240 * LENTO); });
    },
    soltar: activo => {
      document.body.classList.remove('copiando'); sinBurbuja();
      if (!activo || !gs) { if (yaGuardado) return; if (E.selR.size > 1) selReg([r.id]); return; }
      guias.forEach(g => salir(g, [{ opacity: 1 }, { opacity: 0 }], 160, 'ease-in'));
      if (!db && !df) { gs.forEach(o => { o.g.remove(); o.el.classList.remove('origen'); }); return; }
      if (!yaGuardado) guardar();
      const nuevos = new Set();
      const hacer = () => {
        lista.forEach(([x, p], k) => { const q = filas[i0[k] + df]; let y = x; if (copia) y = clona(x); else p.regiones = p.regiones.filter(z => z !== x); y.ini = x.ini + db; q.regiones.push(y); nuevos.add(y.id); });
        E.selR = new Set(nuevos); aplicarSolape(nuevos); renderPistas(); renderInspector();
      };
      conFlip(hacer, { sin: { has: k => nuevos.has(k) } });
      gs.forEach(o => o.g.remove());
      for (const i of nuevos) { const el = $(`#filas [data-reg="${i}"]`); if (el) anima(el, [{ filter: 'brightness(1.25)' }, { filter: 'none' }], 260, 'ease-out'); }
      if (E.inferior === 'editor') renderEditor();
    },
  });
}

function recortar(e, r, p, z) {
  const o = { ...r }, b0 = beatDe(e), fin0 = finR(r); let hecho = false;
  const previa = foto();
  arrastrar(e, {
    umbral: 2, cursor: z === 'bucle' ? 'e-resize' : 'ew-resize',
    mover: (dx, dy, ev) => {
      if (!hecho) { hecho = true; historia.push(previa); futuro.length = 0; }
      autoScroll(ev); const d = beatDe(ev) - b0, tope = o.tipo === 'audio' ? o.max : 999;
      if (z === 'bucle') r.bucle = Math.max(0, ajustar(fin0 + d) - o.ini - o.dur);
      else if (z === 'der') { const t = Math.max(.25, ajustar(fin0 + d) - o.ini); if (o.bucle && t > o.dur) r.bucle = t - o.dur; else { r.bucle = 0; r.dur = Math.min(t, Math.max(o.dur, tope - o.off)); } }
      else { const n = lim(ajustar(o.ini + d), Math.max(0, o.ini - o.off), o.ini + o.dur - .25), k = n - o.ini; r.ini = n; r.off = o.off + k; r.dur = o.dur - k; }
      const el = refrescarReg(r, p), q = el.getBoundingClientRect();
      burbuja(filasB(z === 'bucle' ? 'Loop Region:' : 'Change Length:', [['Position:', posTxt(r.ini)], z === 'bucle' ? ['Loops', coma((r.dur + r.bucle) / r.dur - 1), '', 1] : ['Length:', posTxt(r.dur + r.bucle, true), difTxt(r.dur + r.bucle - o.dur - o.bucle), 1]]), ev.clientX - 60 * Z, q.bottom + 9 * Z);
    },
    cancelar: () => { Object.assign(r, o); if (hecho) historia.pop(); sinBurbuja(); refrescarReg(r, p); },
    soltar: () => { sinBurbuja(); if (hecho) { conFlip(() => { aplicarSolape(new Set([r.id])); renderPistas(); }); renderInspector(); if (E.inferior === 'editor') renderEditor(); } },
  });
}
function crearPasaje(e, p, b) {
  const c = Math.floor(b / 4) * 4; guardar();
  const r = p.tipo === 'audio' ? aud(c, 4, p.nombre, 'guitarra') : mid(c, 4, p.nombre, []);
  conFlip(() => { p.regiones.push(r); aplicarSolape(new Set([r.id])); E.selR = new Set([r.id]); renderPistas(); renderInspector(); });
}
function hacerFundido(e, r, p, b) {
  guardar(); const ent = b - r.ini < (r.dur + r.bucle) / 2;
  arrastrar(e, { cursor: 'ew-resize', mover: (x, y, ev) => { const t = r.dur + r.bucle; if (ent) r.fi = lim(beatDe(ev) - r.ini, 0, t - r.fo); else r.fo = lim(finR(r) - beatDe(ev), 0, t - r.fi); refrescarReg(r, p); burbuja(filasB('Fade', [[ent ? 'Fade In' : 'Fade Out', posTxt(ent ? r.fi : r.fo, true), '', 1]]), ev.clientX, ev.clientY + 18 * Z); }, soltar: () => { sinBurbuja(); renderInspector(); } });
}
function hacerGanancia(e, r, p, el) {
  guardar(); const g0 = r.gan; let el2 = el;
  const pinta = () => { el2.classList.add('ganando'); $('.glin', el2)?.remove(); el2.insertAdjacentHTML('beforeend', `<div class="glin" style="top:calc(${50 - r.gan * 1.7}% + 8px)"><span>${coma(r.gan)} dB</span><span>${coma(r.gan)} dB</span></div>`); };
  pinta();
  arrastrar(e, { cursor: 'ns-resize', mover: (x, y) => { r.gan = lim(Math.round((g0 - y * .15) * 10) / 10, -24, 18); el2 = refrescarReg(r, p); pinta(); }, soltar: () => { refrescarReg(r, p); renderInspector(); } });
}
function renombrar(el, valor, f) {
  const i = document.createElement('input'); i.className = 'ren'; i.value = valor; i.spellcheck = false; el.replaceChildren(i); i.focus(); i.select();
  let ya = false; const fin = ok => { if (ya) return; ya = true; if (ok && i.value.trim() && i.value !== valor) f(i.value.trim()); else { el.textContent = valor; renderPistas(); } };
  i.onblur = () => fin(true); i.onkeydown = e => { e.stopPropagation(); if (e.key === 'Enter') fin(true); if (e.key === 'Escape') fin(false); }; i.onpointerdown = e => e.stopPropagation();
}

// ---------- Rectángulos ----------
function trazarRect(e, alFinal, vivo, cierre) {
  const c = $('#contenido'), x0 = beatDe(e), y0 = yDe(e), d = document.createElement('div'); d.className = 'rect'; let a = x0, b = x0;
  arrastrar(e, {
    umbral: 3, mover: (x, y, ev) => {
      if (!d.isConnected) c.append(d); autoScroll(ev); const x1 = Math.max(0, beatDe(ev)), y1 = yDe(ev); a = Math.min(x0, x1); b = Math.max(x0, x1); const t = Math.min(y0, y1), h = Math.abs(y1 - y0);
      d.style.cssText = `left:${E.hw + a * E.z}px;top:${t}px;width:${(b - a) * E.z}px;height:${h}px`;
      vivo?.(a, b, $$('#filas .fila').filter(f => f.offsetHeight > 2 && f.offsetTop < t + h && f.offsetTop + f.offsetHeight > t).map(f => f.dataset.fila));
    }, soltar: () => { if (d.isConnected) salir(d, [{ opacity: 1 }, { opacity: 0 }], 130, 'ease-out'); alFinal?.(a, b); cierre?.(); },
  });
}
function trazarMarquee(e) {
  const b0 = ajustar(beatDe(e)), y0 = yDe(e); E.marq = null; pintarMarquee();
  arrastrar(e, {
    umbral: 3, cursor: 'crosshair', mover: (x, y, ev) => {
      autoScroll(ev); const b1 = Math.max(0, ajustar(beatDe(ev))), a = Math.min(b0, b1), b = Math.max(b0, b1), y1 = yDe(ev), t = Math.min(y0, y1), h = Math.max(y0, y1);
      const ids = $$('#filas .fila').filter(f => f.offsetHeight > 2 && f.offsetTop < h && f.offsetTop + f.offsetHeight > t).map(f => f.dataset.fila);
      E.marq = b > a ? { a, b, ids: new Set(ids) } : null; pintarMarquee();
      if (E.marq) burbuja(filasB('Marquee', [['Position:', posTxt(a)], ['Length:', posTxt(b - a, true), '', 1]]), ev.clientX + 14 * Z, ev.clientY + 14 * Z);
    }, soltar: act => { sinBurbuja(); if (!act) { E.marq = null; pintarMarquee(); } },
  });
}
function pintarMarquee() {
  $('#marquee')?.remove(); const m = E.marq; if (!m) return;
  const fs = $$('#filas .fila').filter(f => m.ids.has(f.dataset.fila) && f.offsetHeight > 2); if (!fs.length) return;
  const t = fs[0].offsetTop, u = fs.at(-1);
  $('#contenido').insertAdjacentHTML('beforeend', `<div id="marquee" style="--i:${m.a};--d:${m.b - m.a};top:${t}px;height:${u.offsetTop + u.offsetHeight - t}px"></div>`);
}
function cortarMarquee() {
  const m = E.marq, ids = [];
  for (const p of E.pistas) if (m.ids.has(p.id)) for (const r0 of [...p.regiones]) {
    if (finR(r0) <= m.a || r0.ini >= m.b) continue;
    for (const r of materializar(r0, p)) { if (finR(r) <= m.a + 1e-3 || r.ini >= m.b - 1e-3) continue; const x = partir(r, p, m.a) || r; partir(x, p, m.b); ids.push(x.id); }
  }
  return ids;
}

// ---------- Automatización ----------
function pulsarAuto(e, p, h) {
  if (!p) return; const car = e.target.closest('.carril'), capa = $('.auto', car), rc = car.getBoundingClientRect();
  const vDe = ev => lim(1 - ((ev.clientY - rc.top) / rc.height - .1) / .8, 0, 1), rep = () => { capa.innerHTML = autoHTML(p); capa.classList.toggle('plana', !p.auto.length); };
  const b = Math.max(0, beatDe(e)), pt = e.target.closest('.ap'); let k = pt ? +pt.dataset.ap : -1;
  const muestra = (ev, q) => burbuja(filasB('Automation', [['Position:', posTxt(q.b)], ['Volume', dbTxt(posADb(q.v)) + ' dB', '', 1]]), ev.clientX + 12 * Z, ev.clientY + 14 * Z);
  if (h === 'borrador' && k >= 0) { guardar(); p.auto.splice(k, 1); return rep(); }
  if (h === 'autocurva' && e.target.closest('.ah') && p.auto.length > 1) {
    const i = p.auto.findIndex(q => q.b > b); if (i < 1) return; guardar(); const q = p.auto[i], c0 = q.c, sube = q.v > p.auto[i - 1].v; capa.classList.add('tira');
    return arrastrar(e, { cursor: 'ns-resize', mover: (x, y, ev) => { q.c = lim(c0 + (sube ? 1 : -1) * y / 60, -1, 1); rep(); muestra(ev, { b, v: valorAuto(p, b) }); }, soltar: () => { capa.classList.remove('tira'); sinBurbuja(); } });
  }
  if (k < 0 && !e.target.closest('.ah') && h !== 'lapiz') { selPista(p.id); return trazarRect(e); }
  guardar();
  if (k < 0) { const q = { b: ajustar(b), v: valorAuto(p, b) ?? dbAPos(p.vol), c: 0 }; if (h === 'lapiz') q.v = vDe(e); p.auto.push(q); p.auto.sort((x, y) => x.b - y.b); k = p.auto.indexOf(q); rep(); }
  const q = p.auto[k], b0 = beatDe(e), v0 = vDe(e), o = { ...q }; capa.classList.add('tira');
  arrastrar(e, {
    cursor: 'grabbing', mover: (x, y, ev) => {
      const d = beatDe(ev) - b0; q.v = lim(o.v + vDe(ev) - v0, 0, 1); q.b = lim(Math.abs(d) * E.z < 4 ? o.b : ajustar(o.b + d), p.auto[k - 1]?.b ?? 0, p.auto[k + 1]?.b ?? E.total);
      if (Math.abs(q.v - dbAPos(0)) < .015) q.v = dbAPos(0); rep(); muestra(ev, q);
    }, soltar: () => { capa.classList.remove('tira'); sinBurbuja(); refrescarCab(p); },
  });
}
function refrescarCab(p) { const c = $(`#filas [data-fila="${p.id}"] .cab`); if (c) { c.outerHTML = cabHTML(p); medidores = null; } }

// ---------- Cabeceras ----------
function refrescarEstados() { // M, S, R, I sin volver a dibujar las ondas que no cambian
  for (const p of E.pistas) {
    const f = $(`#filas [data-fila="${p.id}"]`); if (!f) continue; const imp = calla(p) && !p.m;
    const t = (s, c, v) => $(s, f).classList.toggle(c, v); t('.bm', 'on', p.m); t('.bm', 'imp', imp); t('.bs', 'on', p.s); t('.br', 'on', p.r); t('.bi', 'on', p.i);
    for (const el of $$('[data-reg]', f)) { const m = !!(buscaR(el.dataset.reg)[0].muda || calla(p)); if (m !== el.classList.contains('muda')) { el.classList.toggle('muda', m); pintarReg(el); } }
  }
  document.body.classList.toggle('hay-solo', haySolo()); $('#bSolo').classList.toggle('on', haySolo());
  renderInspector(); if (E.inferior === 'mezclador') renderMezclador();
}
// Pulsar M o S y arrastrar en vertical lo aplica a varias pistas
function pintarBoton(k) {
  return (el, e) => {
    const p = buscaP(el.closest('[data-id]').dataset.id), v = !p[k], g = E.selP.has(p.id) && E.selP.size > 1 ? [...E.selP].map(buscaP) : [p]; g.forEach(q => { if (q) q[k] = v; }); refrescarEstados(); el.blur();
  };
}
AC.m = pintarBoton('m'); AC.s = pintarBoton('s'); AC.r = pintarBoton('r'); AC.i = pintarBoton('i');
AC.pila = el => alternarPila(buscaP(el.closest('[data-id]').dataset.id));
function alternarPila(p) {
  p.abierta = !p.abierta; const f = $(`#filas [data-fila="${p.id}"]`); $('.cfle', f).classList.toggle('ab', p.abierta); f.classList.toggle('abierta', p.abierta);
  const car = $('.carril', f); car.innerHTML = p.abierta ? `<div class="pnom">${esc(p.nombre)}</div>` : resumenHTML(p); anima(car, [{ opacity: 0 }, { opacity: 1 }], 220, 'ease-out');
  $('#filas').classList.add('plegando');
  hijas(p).forEach(h => $(`#filas [data-fila="${h.id}"]`).classList.toggle('plegada', !p.abierta));
  setTimeout(() => { $('#filas').classList.remove('plegando'); dibujarTodo(); }, 270 * LENTO); dibujarTodo();
  E.marq = null; pintarMarquee();
}
AC.modoAuto = (el, e) => { const p = buscaP(el.closest('[data-id]').dataset.id); menuValores(el, e, ['Read', 'Touch', 'Latch', 'Write'], p.modo, v => { p.modo = v; refrescarCab(p); renderInspector(); }); };

PD.cab = (el, e) => {
  if (e.button || e.target.closest('button,.cvol,.perilla,.caut,input')) return;
  E.foco = 'pistas'; pintarFoco();
  const p = buscaP(el.dataset.id), multi = E.selP.has(p.id) && E.selP.size > 1; if (!multi || e.ctrlKey || e.shiftKey) selPista(p.id, e);
  let g, lin, destino;
  arrastrar(e, {
    umbral: 6, cursor: 'grabbing',
    mover: (dx, dy, ev) => {
      if (!g) { const f = el.closest('.fila'); g = document.createElement('div'); g.className = 'fila cabvuela'; g.style.cssText = f.style.cssText + `;top:${f.offsetTop}px;left:${$('#lienzo').scrollLeft}px`; g.append($('.cab', f).cloneNode(true)); lin = document.createElement('div'); lin.className = 'inserta'; $('#contenido').append(g, lin); f.classList.add('llevada'); anima(g, [{ boxShadow: '0 0 0 #0000' }, { boxShadow: '0 10px 24px #000a' }], 160, 'ease-out', { fill: 'forwards' }); }
      g.style.transform = `translateY(${dy}px)`;
      const fs = $$('#filas .fila').filter(f => f.offsetHeight > 2), y = yDe(ev), k = fs.findIndex(f => y < f.offsetTop + f.offsetHeight / 2), f = fs[k], u = fs.at(-1);
      destino = f ? f.dataset.fila : null; lin.style.top = (f ? f.offsetTop : u.offsetTop + u.offsetHeight) - 1 + 'px';
    },
    cancelar: () => { g?.remove(); lin?.remove(); el.closest('.fila')?.classList.remove('llevada'); },
    soltar: act => {
      if (!act) { if (multi && !e.ctrlKey && !e.shiftKey) selPista(p.id); return; }
      g.remove(); lin.remove(); const bloque = [p, ...hijas(p)], d = destino && buscaP(destino);
      if (d && bloque.includes(d)) { el.closest('.fila').classList.remove('llevada'); return; }
      guardar(); conFlip(() => {
        E.pistas = E.pistas.filter(q => !bloque.includes(q)); const i = d ? E.pistas.indexOf(d) : E.pistas.length; E.pistas.splice(i, 0, ...bloque); if (p.tipo !== 'pila') p.padre = d?.padre || undefined;
        else if (d?.padre) { E.pistas = E.pistas.filter(q => !bloque.includes(q)); E.pistas.splice(E.pistas.indexOf(buscaP(d.padre)), 0, ...bloque); }
        E.pistas = E.pistas.filter(q => q.tipo !== 'pila' || hijas(q).length || q === p); renderPistas(); renderInspector(); if (E.inferior === 'mezclador') renderMezclador();
      });
    },
  });
};
DC.renombrar = el => { const p = buscaP(el.closest('[data-id]').dataset.id); renombrar(el, p.nombre, v => { guardar(); p.nombre = v; renderTodo(); }); };

function insertarPista(p, tras) {
  guardar(); const i = tras ? E.pistas.indexOf(tras) + 1 + (tras.tipo === 'pila' ? hijas(tras).length : 0) : E.pistas.length;
  if (tras?.padre) p.padre = tras.padre; E.pistas.splice(i, 0, p); E.selP = new Set([p.id]); renderTodo();
  const f = $(`#filas [data-fila="${p.id}"]`); $('#filas').classList.add('plegando'); f.classList.add('plegada'); f.offsetHeight; f.classList.remove('plegada');
  setTimeout(() => { $('#filas').classList.remove('plegando'); dibujarTodo(); f.scrollIntoView({ block: 'nearest', behavior: 'smooth' }); }, 270 * LENTO);
}
const CICLO_COLOR = ['verde', 'azul', 'naranja', 'magenta', 'violeta', 'cian', 'rojo', 'ambar'];
function nuevaPista(tipo, nombre, x = {}) {
  const k = E.pistas.filter(p => p.tipo === tipo).length + 1;
  insertarPista(pista(nombre || (tipo === 'audio' ? 'Audio ' : 'Inst. ') + k, tipo === 'audio' ? 'audio' : 'midi', CICLO_COLOR[E.pistas.length % 8], tipo, 0, [], { inst: tipo === 'midi' ? 'Alchemy' : null, ...x }), pistaSel());
}
function duplicarPista(conContenido) {
  const p = pistaSel(); if (!p || p.tipo === 'pila') return aviso('Track Stacks can’t be duplicated in the mockup');
  const c = JSON.parse(JSON.stringify(p)); c.id = uid(); c.regiones = conContenido ? p.regiones.map(r => clona(r)) : []; if (!conContenido) c.auto = []; insertarPista(c, p);
}
function borrarPistas() {
  const s = new Set(E.selP); E.pistas.forEach(p => { if (s.has(p.padre)) s.add(p.id); }); s.delete(E.out.id);
  if (E.pistas.every(p => s.has(p.id))) return aviso('At least one track must remain');
  if (!E.pistas.some(p => s.has(p.id))) return;
  guardar(); const i = E.pistas.findIndex(p => s.has(p.id)); $('#filas').classList.add('plegando');
  for (const id of s) $(`#filas [data-fila="${id}"]`)?.classList.add('plegada');
  setTimeout(() => { $('#filas').classList.remove('plegando'); E.pistas = E.pistas.filter(p => !s.has(p.id)); E.selP = new Set([E.pistas[Math.min(i, E.pistas.length - 1)].id]); limpiarSel(); renderTodo(); }, 250 * LENTO);
}
function crearPila() {
  const ps = E.pistas.filter(p => E.selP.has(p.id) && !p.padre && p.tipo !== 'pila'); if (!ps.length) return aviso('Select tracks that aren’t already in a Track Stack');
  guardar(); const m = pista('Sum ' + (E.pistas.filter(p => p.tipo === 'pila').length + 1), 'pistas', 'verde', 'pila', 0, [], { abierta: true }), i = E.pistas.indexOf(ps[0]);
  conFlip(() => { E.pistas = E.pistas.filter(p => !ps.includes(p)); ps.forEach(p => p.padre = m.id); E.pistas.splice(i, 0, m, ...ps); E.selP = new Set([m.id]); renderTodo(); });
}
function deshacerPila() {
  const p = E.pistas.find(q => E.selP.has(q.id) && q.tipo === 'pila'); if (!p) return aviso('Select the main track of a Track Stack');
  guardar(); conFlip(() => { hijas(p).forEach(h => delete h.padre); E.pistas = E.pistas.filter(q => q !== p); E.selP = new Set(); limpiarSel(); renderTodo(); });
}

// ---------- Zoom ----------
// zObj es el destino; el bucle principal acerca z a él y conserva quieto el punto bajo el cursor
function zoomA(z, px) {
  const l = $('#lienzo'), an = (l.clientWidth - E.hw); px ??= an / 2;
  E.zObj = lim(z, 4, 220); E.ancla = { b: (l.scrollLeft + px) / E.z, px }; pintarZoom();
}
function encuadrar(a, b) { const an = $('#lienzo').clientWidth - E.hw, z = lim(an / (b - a) * .96, 4, 220), l = $('#lienzo'), desde = l.scrollLeft / E.z, z0 = E.z, hasta = Math.max(0, a - (b - a) * .02); E.ancla = null; tween(0, 1, 280, t => { E.z = E.zObj = z0 * Math.pow(z / z0, t); ponerZ(); l.scrollLeft = (desde + (hasta - desde) * t) * E.z; pintarZoom(); }, dibujarTodo); }
let zoomPrevio = null;
const verTodo = () => encuadrar(0, Math.max(16, ...E.pistas.flatMap(p => p.regiones.map(finR))));
function teclaZ() {
  const l = $('#lienzo'), an = l.clientWidth - E.hw, rs = regsSel();
  if (zoomPrevio) { const v = zoomPrevio; zoomPrevio = null; return encuadrar(v[0], v[1]); }
  zoomPrevio = [l.scrollLeft / E.z, (l.scrollLeft + an * .96) / E.z];
  rs.length ? encuadrar(Math.min(...rs.map(([r]) => r.ini)), Math.max(...rs.map(([r]) => finR(r)))) : verTodo();
}
function ponerZ() { $('#contenido').style.setProperty('--z', E.z); $('#pistas').dataset.den = E.z < 7 ? 'c' : E.z < 14 ? 'b' : 'a'; }
let altoT;
function ponerAlto(h, suave) {
  const a = E.fh, f = v => { E.fh = v; $('#pistas').style.setProperty('--fh', v + 'px'); const m = modoFila(); if ($('#pistas').dataset.modo !== m) $('#pistas').dataset.modo = m; pintarZoom(); pintarMarquee(); clearTimeout(altoT); altoT = setTimeout(dibujarTodo, 60); };
  h = lim(h, 20, 180); suave ? tween(a, h, 220, f) : f(h);
}
function pintarZoom() { $('#zh')?.style.setProperty('--p', Math.log(E.zObj / 4) / Math.log(55)); $('#zv')?.style.setProperty('--p', (E.fh - 20) / 160); }
