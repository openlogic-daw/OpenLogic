// Inspector, mezclador, explorador, editores, Smart Controls, panel derecho, plugins y diálogos.

// ---------- Perillas y faders ----------
const buscaFx = id => { for (const p of [...E.pistas, ...E.buses, E.out, E.master]) for (const f of p.fx) if (f.id === id) return [f, p]; return []; };
const KN = {
  pan: { a: -64, b: 63, d: 0, bi: 1, get: p => p.pan, set: (p, v) => p.pan = v, txt: v => v ? (v > 0 ? '+' : '') + v : '' },
  env: { a: 0, b: 127, d: 0, get: (p, x) => p.envios[x].n, set: (p, v, x) => p.envios[x].n = v },
  smart: { a: 0, b: 127, d: 64, get: (p, x) => p.smart[x], set: (p, v, x) => p.smart[x] = v },
  plug: { a: 0, b: 100, d: 50, get: (p, x) => { const [i, k] = x.split(':'), f = buscaFx(i)[0]; return (f.par ??= [50, 30, 65, 40, 80, 50])[k]; }, set: (p, v, x) => { const [i, k] = x.split(':'); buscaFx(i)[0].par[k] = v; } },
};
const angulo = (K, v) => K.bi ? v / 64 * 135 : (v - K.a) / (K.b - K.a) * 270 - 135;
function perillaHTML(k, p, x = '', c = '') { const K = KN[k], v = K.get(p, x); return `<div class="perilla ${c}${K.bi ? ' bi' : ''}" tabindex="-1" data-pd="perilla" data-dc="perilla" data-k="${k}" data-kid="${p.id}" data-x="${x}" style="--a:${angulo(K, v)}deg"><i></i>${K.txt ? `<span>${K.txt(v)}</span>` : ''}</div>`; }
function ponerPerilla(k, id, x, v) {
  const K = KN[k], p = buscaP(id); K.set(p, v, x);
  for (const el of $$(`.perilla[data-k="${k}"][data-kid="${id}"][data-x="${x}"]`)) { el.style.setProperty('--a', angulo(K, v) + 'deg'); if (K.txt) $('span', el).textContent = K.txt(v); const n = el.parentElement.querySelector('.kval'); if (n) n.textContent = Math.round(v); }
}
PD.perilla = (el, e) => { if (e.button) return; const { k, kid, x } = el.dataset, K = KN[k], v0 = K.get(buscaP(kid), x); guardar(); el.classList.add('girando'); arrastrar(e, { cursor: 'ns-resize', mover: (dx, dy, ev) => ponerPerilla(k, kid, x, Math.round(lim(v0 - (dy - dx * .5) * (ev.shiftKey ? .15 : .8), K.a, K.b))), soltar: () => el.classList.remove('girando') }); };
DC.perilla = el => { const { k, kid, x } = el.dataset, K = KN[k]; tween(K.get(buscaP(kid), x), K.d, 200, v => ponerPerilla(k, kid, x, Math.round(v))); };

const MARCAS = [0, 3, 6, 9, 12, 15, 18, 21, 24, 30, 35, 40, 45, 50, 60];
const posMed = db => { const d = -db; if (d <= 0) return 1; if (d >= 60) return 0; const i = MARCAS.findIndex(m => m > d) - 1; return 1 - (i + (d - MARCAS[i]) / (MARCAS[i + 1] - MARCAS[i])) / 14; };
function ponerVol(p, db) {
  p.vol = lim(db, -60, 6); const v = dbAPos(p.vol);
  for (const el of $$(`[data-vol="${p.id}"]`)) el.style.setProperty('--v', v); for (const el of $$(`[data-dbt="${p.id}"]`)) el.textContent = dbTxt(p.vol);
}
function arrastrarVol(el, e, largo, eje) {
  if (e.button) return; const p = buscaP(el.dataset.vol), g = E.selP.has(p.id) && E.selP.size > 1 ? [...E.selP].map(buscaP).filter(Boolean) : [p]; guardar();
  const v0 = dbAPos(p.vol), db0 = g.map(q => q.vol); el.classList.add('moviendo');
  // Con varias elegidas, cada una conserva su diferencia en dB
  arrastrar(e, { cursor: eje ? 'ns-resize' : 'ew-resize', mover: (dx, dy, ev) => { let db = posADb(v0 + (eje ? -dy : dx) / largo * (ev.shiftKey ? .2 : 1)); if (Math.abs(db) < .35) db = 0; const d = db - p.vol + (p.vol - db0[g.indexOf(p)]); g.forEach((q, i) => ponerVol(q, db0[i] + d)); }, soltar: () => el.classList.remove('moviendo') });
}
PD.volH = (el, e) => arrastrarVol(el, e, el.offsetWidth - 20, false);
PD.volV = (el, e) => arrastrarVol(el, e, el.offsetHeight - 36, true);
DC.vol0 = el => { const p = buscaP(el.dataset.vol); guardar(); tween(p.vol, 0, 220, v => ponerVol(p, v)); };

// ---------- Canal ----------
const bandasIni = () => [[30, 0], [80, 2], [200, -3], [500, 0], [1200, 1.5], [3500, 3], [8000, 0], [15000, 1]].map(([f, g]) => ({ f, g }));
const xF = f => Math.log(f / 20) / Math.log(1000), fX = x => 20 * Math.pow(1000, x);
const eqEn = (bs, x) => bs.reduce((s, b) => s + b.g * Math.exp(-((x - xF(b.f)) ** 2) / .008), 0);
function curvaEq(bs, w, h, n = 60) { let d = ''; for (let i = 0; i <= n; i++) d += `${i ? 'L' : 'M'}${(i / n * w).toFixed(1)} ${(h / 2 - eqEn(bs, i / n) / 18 * h / 2).toFixed(1)}`; return d; }
const ran = (c, t, ac, x = '') => `<button class="ran ${c}" data-ac="${ac}" ${x}><span>${t}</span></button>`;
function canalHTML(p, { nfx, nenv, mez }) {
  const eq = p.fx.find(f => f.n === 'Channel EQ' && f.on), esMaster = p.tipo === 'master', sal = p.tipo === 'salida', con = !sal && !esMaster && p.tipo !== 'bus' && p.tipo !== 'pila';
  if (eq) eq.eq ??= bandasIni();
  const fxs = p.fx.map((f, i) => `<button class="ran azul${f.on ? '' : ' apag'}" data-ac="fx" data-cx="fx" data-fx="${f.id}" data-ay="${esc(f.n)}|Click to open the plug-in window. Right-click for more options."><span>${esc(f.n)}</span></button>`).join('');
  return `<div class="canal${E.selP.has(p.id) ? ' sel' : ''}${p.padre ? ' chija' : ''} t-${p.tipo}" data-id="${p.id}" style="${varsColor(p.color)}">
    <div class="z z-aj">${esMaster ? '' : ran('gris tenue', 'Setting', 'ajuste')}</div>
    <div class="z z-gr">${esMaster ? '' : '<i class="gr"></i>'}</div>
    <div class="z z-eq">${esMaster ? '' : `<button class="ceq" data-ac="eq" data-ay="Channel EQ|Click to open it.">${eq ? `<svg viewBox="0 0 70 30" preserveAspectRatio="none"><path class="ef" d="${curvaEq(eq.eq, 70, 30, 40)}V30H0z"/><path class="el" d="${curvaEq(eq.eq, 70, 30, 40)}"/></svg>` : mez ? '' : 'EQ'}</button>`}</div>
    <div class="z z-en">${p.inst ? ran('verde', esc(p.inst), 'inst', 'data-ay="Instrument|Click to choose another instrument."') : esMaster ? '' : ran('gris', ico(p.regiones[0]?.mono ? 'mono' : 'estereo') + (p.entrada || p.tipo === 'pila' ? `<em>${p.entrada || 'Bus 4'}</em>` : ''), 'entrada')}</div>
    <div class="z z-fx" style="height:${nfx * 21}px">${esMaster ? '' : fxs + `<button class="ran vacia" data-ac="fxNuevo" style="${p.fx.length ? '' : 'height:' + Math.min(nfx, 2) * 20 + 'px'}" data-ay="Audio Effect slot|Click to insert a plug-in."><span>${p.fx.length || mez ? '' : 'Audio FX'}</span>${ico('sube_baja')}</button>`}</div>
    <div class="z z-env" style="height:${nenv * 21}px">${con ? p.envios.map((v, i) => `<div class="envio">${ran('azul', v.bus, 'envio')}${perillaHTML('env', p, i, 'mini')}</div>`).join('') + (p.envios.length < nenv ? `<button class="ran vacia" data-ac="envNuevo"><span>${mez ? '' : 'Sends'}</span>${ico('sube_baja')}</button>` : '') : ''}</div>
    <div class="z z-sal">${p.salida ? ran('gris', p.salida, 'salida') : ''}</div>
    <div class="z z-gru">${esMaster ? '' : `<button class="ran vacia" data-ac="grupo"><span>${mez ? '' : 'Group'}</span></button>`}</div>
    <div class="z z-au"><button class="ran gris leer${p.auto.length ? ' esc' : ''}" data-ac="modoAutoC"><span>${p.modo}</span></button></div>
    <div class="z z-ic">${ico(p.icono)}</div>
    <div class="z z-pan">${esMaster ? '' : perillaHTML('pan', p)}</div>
    <div class="z z-db"><span data-dbt="${p.id}">${dbTxt(p.vol)}</span><span class="pico" data-pico="${p.id}" data-ac="pico">${p._pico > -60 ? coma(p._pico) : ''}</span></div>
    <div class="z z-fad"><div class="fader" data-pd="volV" data-dc="vol0" data-vol="${p.id}" style="--v:${dbAPos(p.vol)}"><i class="frie"></i><i class="ftic"></i><b></b></div><div class="fesc">${MARCAS.map(m => `<span>${m}</span>`).join('')}</div><div class="fmed"><i data-medv="${p.id}"></i></div></div>
    <div class="z z-ri">${con ? `<span class="par"><button class="br${p.r ? ' on' : ''}" data-ac="r">R</button><button class="bi${p.i ? ' on' : ''}" data-ac="i">I</button></span>` : sal ? '<button class="bnc" data-ac="bounce">Bnc</button>' : ''}</div>
    <div class="z z-ms"><button class="bm${p.m ? ' on' : ''}${calla(p) && !p.m && con ? ' imp' : ''}" data-ac="${esMaster || sal ? 'mFijo' : 'm'}">M</button>${esMaster ? '<button>D</button>' : `<button class="bs${p.s ? ' on' : ''}" data-ac="${sal ? 'mFijo' : 's'}">S</button>`}</div>
    ${mez ? `<div class="z z-pi">${p.tipo === 'pila' ? `<button class="cfle${p.abierta ? ' ab' : ''}" data-ac="pilaMez">${ico('derecha')}</button>` : ''}</div>` : ''}
    <div class="z z-nom" data-pd="canalSel" data-cx="pista" data-id="${p.id}">${esc(p.nombre)}</div>
  </div>`;
}
const canalDe = el => buscaP(el.closest('[data-id]').dataset.id);
const reCanales = () => { renderInspector(); if (E.inferior === 'mezclador') renderMezclador(); };
PD.canalSel = (el, e) => { if (!e.button && el.closest('#mezclador')) selPista(el.dataset.id, e); };
AC.pilaMez = el => { alternarPila(canalDe(el)); renderMezclador(); };
AC.mFijo = el => el.classList.toggle('on');
AC.pico = el => { const p = canalDe(el); p._pico = -80; for (const q of $$(`[data-pico="${p.id}"]`)) { q.textContent = ''; q.className = 'pico'; } };
AC.ajuste = (el, e) => abrirMenu([{ buscar: 1 }, { t: 'Warm Vocal' }, { t: 'Full Bass' }, { t: 'Tight Drums' }, '-', { t: 'Save Channel Strip Setting as…' }, { t: 'Copy Channel Strip Setting', k: 'Alt Ctrl C' }, { t: 'Paste Channel Strip Setting', k: 'Alt Ctrl V' }, '-', { t: 'Reset Channel Strip' }], { ancla: el, e });
AC.eq = el => { const p = canalDe(el); let f = p.fx.find(x => x.n === 'Channel EQ'); if (!f) { guardar(); f = { id: uid(), n: 'Channel EQ', on: true }; p.fx.unshift(f); reCanales(); } abrirPlugin(f, p, el); };
AC.entrada = (el, e) => { const p = canalDe(el); menuValores(el, e, ['Input 1', 'Input 2', 'Input 3', 'Input 4', '-', 'Bus 1', 'Bus 2', 'Bus 4'], p.entrada, v => { p.entrada = v; reCanales(); }); };
AC.salida = (el, e) => { const p = canalDe(el); menuValores(el, e, ['No Output', 'Stereo Out', '-', 'Bus 3', 'Bus 1', 'Bus 2', 'Bus 3'], p.salida, v => { p.salida = v; reCanales(); }); };
AC.grupo = (el, e) => abrirMenu([{ t: 'No Group', marca: true }, '-', { t: 'Group 1: (new)', marca: false }, { t: 'Group 2: (new)', marca: false }, '-', { t: 'Open Group Settings…', k: 'Shift Alt G', marca: false }], { ancla: el, e });
AC.modoAutoC = (el, e) => { const p = canalDe(el); menuValores(el, e, ['Read', 'Touch', 'Latch', 'Write'], p.modo, v => { p.modo = v; reCanales(); if (E.auto) refrescarCab(p); }); };
AC.envNuevo = AC.envio = (el, e) => { const p = canalDe(el), i = $$('.envio .ran', el.closest('.z')).indexOf(el), act = p.envios[i]; abrirMenu([{ t: 'No Send', marca: !act, ok: () => { if (act) { guardar(); p.envios.splice(i, 1); reCanales(); } } }, '-', { t: 'Bus', marca: false, sub: Array.from({ length: 8 }, (_, k) => ({ t: `Bus ${k + 1}${k < 2 ? ' → ' + E.buses[k].nombre : ''}`, marca: act?.bus === `Bus ${k + 1}`, ok: () => { guardar(); act ? act.bus = `Bus ${k + 1}` : p.envios.push({ bus: `Bus ${k + 1}`, n: 64 }); reCanales(); } })) }], { ancla: el, e }); };
const itemsFx = f => [{ buscar: 1 }, { titulo: 'Recent' }, ...['Compressor', 'ChromaVerb'].map(n => ({ t: n, ok: () => f(n) })), '-', ...Object.entries(CATEGORIAS_FX).map(([c, l]) => ({ t: c, sub: l.map(n => ({ t: n, ok: () => f(n) })) })), '-', ...Object.entries(VST_EJEMPLO).map(([c, l]) => ({ t: c, sub: l.map(n => ({ t: n, ok: () => f(n) })) }))];
const itemsInst = f => [{ buscar: 1 }, ...Object.entries(CATEGORIAS_INST).map(([c, l]) => ({ t: c, sub: l.map(n => ({ t: n, ok: () => f(n) })) })), '-', { t: 'VST3', sub: [{ t: 'Synth A (VST3)', ok: () => f('Synth A (VST3)') }] }];
function ponerFx(p, n) { guardar(); const f = { id: uid(), n, on: true }; p.fx.push(f); reCanales(); for (const el of $$(`[data-fx="${f.id}"]`)) anima(el, [{ opacity: 0, transform: 'scale(.85)' }, { opacity: 1, transform: 'none' }], 260, MUELLE); return f; }
AC.fxNuevo = (el, e) => { const p = canalDe(el); abrirMenu(itemsFx(n => ponerFx(p, n)), { ancla: el, e }); };
AC.inst = (el, e) => { const p = canalDe(el); abrirMenu(itemsInst(n => { guardar(); p.inst = n; reCanales(); }), { ancla: el, e }); };
AC.fx = el => { const [f, p] = buscaFx(el.dataset.fx); abrirPlugin(f, p, el); };
CX.fx = (el, e) => { const [f, p] = buscaFx(el.dataset.fx); abrirMenu([{ t: 'Open', ok: () => abrirPlugin(f, p, el) }, { t: f.on ? 'Bypass' : 'Turn On', k: 'Alt Click', ok: () => { f.on = !f.on; reCanales(); } }, '-', { t: 'Replace With', sub: () => itemsFx(n => { guardar(); f.n = n; delete f.eq; reCanales(); }) }, { t: 'No Plug-in', ok: () => { guardar(); p.fx = p.fx.filter(x => x !== f); $(`.plug[data-plug="${f.id}"]`)?.remove(); reCanales(); } }], { x: e.clientX, y: e.clientY, e }); };

// ---------- Inspector ----------
const plegados = { general: true, cuantizar: false, fundidos: true, detalles: true, pista: true, pasaje: false };
const sec = (id, t, cont, c = '') => `<div class="isec ${c}${plegados[id] ? '' : ' ab'}"><button class="ishe" data-ac="seccion" data-s="${id}">${t}${ico('derecha')}</button><div class="iscu"><div>${cont}</div></div></div>`;
const linea = (t, v, ac = '', x = '') => `<div class="ilin"><span>${t}</span>${ac ? `<button class="ival" data-ac="${ac}" ${x}>${v}${ico('sube_baja')}</button>` : `<span class="ival fijo">${v}</span>`}</div>`;
const num = (t, k, v, u = '') => `<div class="ilin"><span>${t}</span><span class="inum" data-pd="num" data-k="${k}"><b>${v}</b> ${u}</span></div>`;
const PR = { // parámetros numéricos arrastrables del pasaje
  swing: { a: 50, b: 75, get: r => r.swing ?? 50, set: (r, v) => r.swing = v }, trans: { a: -24, b: 24, get: r => r.trans ?? 0, set: (r, v) => r.trans = v },
  gan: { a: -24, b: 18, get: r => r.gan, set: (r, v) => r.gan = v }, fi: { a: 0, b: 16, get: r => r.fi, set: (r, v) => r.fi = Math.min(v, r.dur) }, fo: { a: 0, b: 16, get: r => r.fo, set: (r, v) => r.fo = Math.min(v, r.dur) },
};
PD.num = (el, e) => { const rs = regsSel(); if (!rs.length) return; const K = PR[el.dataset.k], v0 = rs.map(([r]) => K.get(r)); guardar(); el.classList.add('edita'); arrastrar(e, { cursor: 'ns-resize', mover: (x, y) => { rs.forEach(([r, p], i) => { K.set(r, lim(v0[i] - Math.round(y / 4), K.a, K.b)); refrescarReg(r, p); }); $('b', el).textContent = K.get(rs[0][0]); }, soltar: () => el.classList.remove('edita') }); };
const VALORES_Q = ['Off', '-', '1/4 Note', '1/8 Note', '1/16 Note', '1/32 Note', '-', '1/8 Triplet (1/12)', '1/16 Triplet (1/24)'];
const pasoQ = q => ({ '1/4 Note': 1, '1/8 Note': .5, '1/16 Note': .25, '1/32 Note': .125, '1/8 Triplet (1/12)': 1 / 3, '1/16 Triplet (1/24)': 1 / 6 }[q]);
function cuantizar(notas, q, fuerza = 1, swing = 50) { const s = pasoQ(q); if (!s) return; for (const n of notas) { const k = Math.round(n.b / s); let d = k * s; if (k % 2) d += s * (swing - 50) / 50; n.b = Math.max(0, n.b + (d - n.b) * fuerza); } }
AC.cuant = (el, e) => { const rs = regsSel(); menuValores(el, e, VALORES_Q, rs[0]?.[0].q || 'Off', v => { if (!rs.length) return aviso('Select a region to quantize it'); guardar(); rs.forEach(([r, p]) => { r.q = v; if (r.notas) { cuantizar(r.notas, v); refrescarReg(r, p); } }); renderInspector(); if (E.inferior === 'editor') renderEditor(); }); };
AC.seccion = el => { const s = el.dataset.s; plegados[s] = !plegados[s]; el.parentElement.classList.toggle('ab', !plegados[s]); };
AC.mudaReg = () => silenciarSel();
AC.bucleReg = () => alternarBucle();
function alternarBucle() { const rs = regsSel(); if (!rs.length) return aviso('Select a region to loop it'); guardar(); const v = !rs[0][0].bucle; rs.forEach(([r, p]) => { const sig = Math.min(...p.regiones.filter(x => x !== r && x.ini >= r.ini + r.dur - .01).map(x => x.ini), r.ini + r.dur + 32); r.bucle = v ? Math.max(0, sig - r.ini - r.dur) : 0; }); renderPistas(); renderInspector(); if (v && !rs[0][0].bucle) aviso('There is no free space to the right for the loop'); }
AC.colorP = (el, e) => menuColor(el, e);
function menuColor(ancla, e, pos) { const ps = [...E.selP].map(buscaP); abrirMenu(Object.keys(COLORES).map(c => ({ t: NOMBRE_COLOR[c], punto: COLORES[c].ci, marca: ps[0]?.color === c, ok: () => { guardar(); ps.forEach(p => p.color = c); renderTodo(); } })), pos || { ancla, e }); }

function renderInspector() {
  const rs = regsSel(), r = rs[0]?.[0], p = pistaSel(), marca = (v, ac) => `<button class="casilla${v ? ' on' : ''}" data-ac="${ac}">${v ? ico('marca') : ''}</button>`;
  const tit = rs.length > 1 ? rs.length + ' selected' : r ? r.nombre : p.tipo === 'audio' ? 'Audio' : 'MIDI', igual = (f, d) => rs.length && rs.some(([x]) => f(x) !== f(r)) ? '✱' : r ? f(r) : d;
  $('#insPasaje').innerHTML = sec('pasaje', `<b>${r ? 'Region:' : 'Region Defaults:'}</b><em>${esc(tit)}</em>`, `<div class="icaja">${sec('general', 'General', `<div class="ilin"><span>Mute</span>${marca(r?.muda, 'mudaReg')}</div><div class="ilin"><span>Loop</span>${marca(r?.bucle, 'bucleReg')}</div>${r?.tipo === 'audio' ? num('Gain', 'gan', igual(x => x.gan, 0), 'dB') : num('Transpose', 'trans', igual(x => x.trans ?? 0, 0))}`, 'sub')}
    ${sec('cuantizar', 'Quantize', linea('Quantize', igual(x => x.q || 'Off', 'Off'), 'cuant') + num('Q-Swing', 'swing', igual(x => x.swing ?? 50, 50), '%'), 'sub')}
    ${!r || r.tipo === 'audio' ? sec('fundidos', 'Fades', num('Fade In', 'fi', coma(r?.fi ?? 0), 't') + num('Fade Out', 'fo', coma(r?.fo ?? 0), 't'), 'sub') : ''}
    ${sec('detalles', 'Details', linea('Position', r ? posTxt(r.ini) : '–') + linea('Length', r ? posTxt(r.dur + r.bucle, true) : '–'), 'sub')}</div>`);
  $('#insPista').innerHTML = sec('pista', `<b>Track:</b><em>${esc(E.selP.size > 1 ? E.selP.size + ' selected' : p.nombre)}</em>`, `<div class="icaja"><div class="ilin"><span>Icon</span><span class="iic" style="color:${tono(p).ci}">${ico(p.icono)}</span></div><div class="ilin"><span>Color</span><button class="icol" style="background:${tono(p).ci}" data-ac="colorP" aria-label="Color"></button></div>${p.tipo === 'audio' ? linea('Freeze Mode', 'Source Only') + linea('Flex Mode', 'Off') : p.tipo === 'midi' ? linea('Default Region Type', 'MIDI') + linea('MIDI Input', 'All') : linea('Freeze Mode', 'Pre Fader')}</div>`);
  const sel = [...E.selP].map(buscaP).find(Boolean) || p, d = sel === E.out ? E.master : sel.padre ? buscaP(sel.padre) : sel === E.master ? E.out : E.out, op = { nfx: Math.max(2, sel.fx.length + 1, d.fx.length + 1), nenv: Math.max(1, sel.envios.length + 1), mez: false };
  $('#insCanales').innerHTML = canalHTML(sel, op) + canalHTML(d, op); medidores = null;
}

// ---------- Mezclador ----------
const FILTROS = { audio: 'Audio', midi: 'Inst', bus: 'Aux', salida: 'Output', master: 'Master/VCA' }; E.filtros = new Set(Object.keys(FILTROS));
function renderMezclador() {
  const cj = $('#inferior .canales'), sx = cj?.scrollLeft, sy = $('#mezclador .mcu')?.scrollTop;
  let cs = visibles(); if (E.mezVista === 'All') cs = [...cs, ...E.buses]; cs = [...cs, E.out, E.master];
  if (E.mezVista === 'Single') { const s = [...E.selP].map(buscaP).filter(Boolean); cs = [...s, ...new Set(s.map(p => p.padre && buscaP(p.padre)).filter(Boolean)), E.out].filter((c, i, a) => a.indexOf(c) === i); }
  cs = cs.filter(c => E.filtros.has(c.tipo === 'pila' ? 'bus' : c.tipo));
  const op = { nfx: Math.max(3, ...cs.map(c => c.fx.length + 1)), nenv: Math.max(2, ...cs.map(c => c.envios.length + 1)), mez: true };
  const et = [['aj', 'Setting'], ['gr', ''], ['eq', 'EQ'], ['on Track', 'Input'], ['fx', 'Audio FX'], ['env', 'Sends'], ['sal', 'Output'], ['gru', 'Group'], ['au', 'Automation'], ['ic', 'Track Icon'], ['pan', 'Pan'], ['db', 'dB'], ['fad', ''], ['ri', ''], ['ms', 'Mute / Solo'], ['pi', ''], ['nom', 'Name']];
  $('#mezclador').innerHTML = `<div class="pbar"><span class="grupo"><button data-ac="menuMez">Edit${ico('abajo')}</button><button data-ac="menuMez">Options${ico('abajo')}</button><button data-ac="menuMez">View${ico('abajo')}</button></span><span class="hueco"></span><span class="grupo seg">${['Single', 'Tracks', 'All'].map(v => `<button class="${E.mezVista === v ? 'on' : ''}" data-ac="mezVista" data-v="${v}">${v}</button>`).join('')}</span><span class="hueco"></span><span class="grupo filt">${Object.entries(FILTROS).map(([k, v]) => `<button class="${E.filtros.has(k) ? 'on' : ''}" data-ac="filtro" data-v="${k}">${v}</button>`).join('')}</span></div>
  <div class="mcu"><div class="metq">${et.map(([k, t]) => `<div class="z z-${k}"${k === 'fx' ? ` style="height:${op.nfx * 21}px"` : k === 'env' ? ` style="height:${op.nenv * 21}px"` : ''}>${t}</div>`).join('')}</div><div class="canales">${cs.map(c => canalHTML(c, op)).join('')}</div></div>`;
  const n = $('#mezclador .mcu'); n.scrollTop = sy ?? 9999; $('#inferior .canales').scrollLeft = sx || 0; medidores = null;
}
AC.menuMez = (el, e) => abrirMenu([{ t: 'Copy' }, { t: 'Paste' }, '-', { t: 'Select All Channel Strips', ok: () => { E.selP = new Set(E.pistas.map(p => p.id)); renderMezclador(); renderPistas(); } }, { t: 'Clear Overload Flag', ok: () => { for (const p of [...E.pistas, ...E.buses, E.out, E.master]) p._pico = -80; for (const q of $$('.pico')) { q.textContent = ''; q.className = 'pico'; } } }], { ancla: el, e });
AC.mezVista = el => { E.mezVista = el.dataset.v; renderMezclador(); };
AC.filtro = el => { const v = el.dataset.v; E.filtros.has(v) ? E.filtros.delete(v) : E.filtros.add(v); renderMezclador(); };

// ---------- Explorador ----------
const EX = { cat: 'Effects', q: '', sel: null, vinc: true, etq: new Set() };
const listaEx = () => {
  const fx = Object.entries(CATEGORIAS_FX).flatMap(([c, l]) => l.map(n => ({ n, c, t: 'fx', col: '#3d7ff0' }))).concat(VST_EJEMPLO.VST3.slice(1).concat(VST_EJEMPLO.VST2).map(n => ({ n, c: 'VST', t: 'fx', col: '#3d7ff0' })));
  const ins = Object.entries(CATEGORIAS_INST).flatMap(([c, l]) => l.map(n => ({ n, c, t: 'inst', col: '#35c04f' }))).concat([{ n: 'Synth A (VST3)', c: 'VST', t: 'inst', col: '#35c04f' }]);
  const pre = ['Warm Vocal', 'Full Bass', 'Tight Drums', 'Large Hall', 'Quarter Note Delay'].map(n => ({ n, c: 'Preset', t: 'pre', col: '#e6c32e' }));
  return { 'All': [...ins, ...fx, ...pre], 'Instruments': ins, 'Effects': fx, 'Plug-in Presets': pre }[EX.cat] || [];
};
function renderExplorador() {
  const cats = [['All', 'cuadros'], '-', ['Instruments', 'teclas'], ['Effects', 'perilla'], '-', ['Plug-in Presets', 'ajustes'], '-', ['Your Patches', 'carpeta', 1], ['User Loops', 'carpeta', 1]];
  $('#exCats').innerHTML = cats.map(c => c === '-' ? '<hr>' : `<button class="${EX.cat === c[0] ? 'on' : ''}" data-ac="exCat" data-v="${c[0]}">${ico(c[1])}${c[0]}</button>`).join('').replace(/(<hr>)(?=<button[^>]*data-v="Your P)/, '$1<small>Locations</small>'); listaExplorador();
}
function listaExplorador() {
  const todo = listaEx(), etqs = [...new Set(todo.map(x => x.c))], q = EX.q.toLowerCase(), l = todo.filter(x => (!q || x.n.toLowerCase().includes(q)) && (!EX.etq.size || EX.etq.has(x.c)));
  $('#exEtq').innerHTML = etqs.length > 1 ? etqs.map((c, i) => `<button class="${EX.etq.has(c) ? 'on' : ''}" style="--e:${['#c85a12', '#8b35b8', '#1f8a57', '#2a68c8', '#b02c6d', '#8a7412', '#3c7f8f', '#6d5ad0'][i % 8]}" data-ac="exEtq" data-v="${c}">${c}</button>`).join('') : '';
  $('#exLista').innerHTML = l.length ? l.map(x => `<div class="exi${EX.sel === x.n ? ' on' : ''}" data-ac="exSel" data-dc="exPoner" data-n="${esc(x.n)}" data-t="${x.t}"><i style="background:${x.col}"></i>${esc(x.n)}</div>`).join('') : `<p class="nada">${q ? 'No Results' : 'Empty Folder'}</p>`; $('#exPie').textContent = `${l.length} items`;
}
AC.exCat = el => { EX.cat = el.dataset.v; EX.etq.clear(); renderExplorador(); };
AC.exEtq = el => { const v = el.dataset.v; EX.etq.has(v) ? EX.etq.delete(v) : EX.etq.add(v); listaExplorador(); };
AC.exSel = el => { EX.sel = el.dataset.n; for (const x of $$('.exi')) x.classList.toggle('on', x === el); };
AC.exVinc = el => el.classList.toggle('on');
DC.exPoner = el => { const p = pistaSel(), { n, t } = el.dataset; if (t === 'pre') return aviso('These presets are placeholders'); if (t === 'inst') { if (p.tipo !== 'midi') return aviso('Choose a software instrument track'); guardar(); p.inst = n; reCanales(); } else ponerFx(p, n); aviso(`${n} → ${p.nombre}`); };

// ---------- Editor: piano roll, patrón o audio ----------
const PN = { alto: 16, q: '1/16 Note', fuerza: 100, swing: 50, her: 'puntero' };
const colVel = v => `--h:${Math.round(215 - v / 127 * 215)}`;
const barraEd = (tabs, act, x = '') => `<div class="etabs"><span class="grupo seg">${tabs.map(t => `<button class="${t === act ? 'on' : ''}" ${t === act ? '' : `data-ac="tabNo" data-v="${t}"`}>${t}</button>`).join('')}</span></div>${x}`;
AC.tabNo = el => noEsta(el.dataset.v);
function renderEditor() {
  const [r, p] = E.ed ? buscaR(E.ed) : [], c = $('#editor');
  for (const x of $$('#filas [data-reg]')) x.classList.toggle('editando', E.inferior === 'editor' && x.dataset.reg === E.ed);
  if (!r) { c.innerHTML = `<div class="nada grande">${ico('lapiz')}<p>Double-click a region to edit it here</p></div>`; return; }
  c.style.cssText = varsColor(p.color); r.tipo === 'midi' ? renderPiano(c, r, p) : r.tipo === 'patron' ? renderPatron(c, r, p) : renderAudio(c, r, p); pintarCabezal();
}
function acorde(ns) {
  const pc = [...new Set(ns.map(n => n.n % 12))]; if (pc.length < 3) return '';
  const T = { '0,4,7': '', '0,3,7': 'm', '0,3,6': 'dim', '0,4,8': 'aug', '0,5,7': 'sus4', '0,2,7': 'sus2', '0,4,7,11': 'maj7', '0,3,7,10': 'm7', '0,4,7,10': '7' };
  const bajo = Math.min(...ns.map(n => n.n)) % 12; for (const raiz of [bajo, ...pc]) { const k = pc.map(x => (x - raiz + 12) % 12).sort((a, b) => a - b).join(); if (k in T) return ` (${NOMBRES[raiz]}${T[k]})`; } return '';
}
const desl = (k, t, v, a, b, u = '') => `<div class="ped"><span>${t}</span><b>${v}${u}</b><div class="desl" data-pd="desl" data-k="${k}" data-a="${a}" data-b="${b}" style="--p:${(v - a) / (b - a)}"><i></i></div></div>`;
const notaHTML = n => `<div class="nota${E.selN.has(n.id) ? ' sel' : ''}" data-nota="${n.id}" style="--i:${n.b};--d:${n.d};top:${(127 - n.n) * PN.alto}px;${colVel(n.v)}"><i style="width:calc((100% - 6px)*${n.v / 127})"></i></div>`;
function renderPiano(c, r, p) {
  const s = $('.plz', c), sx = s?.scrollLeft, sy = s?.scrollTop, mismo = c.dataset.reg === r.id; c.dataset.reg = r.id;
  for (const i of E.selN) if (!r.notas.some(n => n.id === i)) E.selN.delete(i);
  const teclas = Array.from({ length: 128 }, (_, i) => 127 - i).map(n => `<div class="tec${[1, 3, 6, 8, 10].includes(n % 12) ? ' neg' : ''}" data-tec="${n}">${n % 12 === 0 ? nomNota(n) : ''}</div>`).join('');
  c.innerHTML = barraEd(['Piano Roll', 'Score', 'Smart Tempo'], 'Piano Roll', `<div class="pbar"><span class="grupo"><button data-ac="menuPiano">Edit${ico('abajo')}</button><button data-ac="menuPiano">Functions${ico('abajo')}</button><button data-ac="menuPiano">View${ico('abajo')}</button></span><span class="grupo"><button class="on" data-ay="Catch Playhead">${ico('catch')}</button></span><span class="hueco"></span><span class="grupo"><button data-ac="herPiano" data-ay="Left-click Tool|Pointer, Pencil, or Eraser.">${ico(PN.her)}${ico('abajo')}</button></span><span class="hueco"></span><span class="pinfo" id="pinfo"></span><span class="deslz">${ico('flechash')}<div class="desl" data-pd="desl" data-k="pz" data-a="24" data-b="260" style="--p:${(E.pz - 24) / 236}"><i></i></div></span></div>`) +
    `<div class="pcu"><div class="pins"><div class="ptit"></div><div class="pcaja"><small>Time Quantize (classic)</small><div class="pfil"><button class="desp" data-ac="pq">${PN.q}${ico('sube_baja')}</button><button class="bq" data-ac="aplicarQ" data-ay="Quantize|Quantizes the selected notes, or all notes.|Q">Q</button></div>${desl('fuerza', 'Strength', PN.fuerza, 0, 100)}${desl('swing', 'Swing', PN.swing, 50, 75)}</div><div class="pcaja" id="pvel"></div></div>
    <div class="plz"><div class="pco" style="--z:${E.pz};--n:${r.dur}"><div class="preg"><div class="pesq"></div><div class="prr">${Array.from({ length: Math.ceil(r.dur / 1) }, (_, i) => `<span style="--i:${i}" class="${i % 4 ? 't' : ''}">${i % 4 ? `${Math.floor((r.ini + i) / 4) + 1} ${i % 4 + 1}` : Math.floor((r.ini + i) / 4) + 1}</span>`).join('')}<div class="pfr">${esc(r.nombre)}</div></div></div><div class="pte">${teclas}</div><div class="png" data-pd="png"><div class="pcab" id="pcab"></div>${r.notas.map(n => notaHTML({ ...n, b: n.b - r.off })).join('')}</div></div></div></div>`;
  const l = $('.plz', c); if (mismo && sy !== undefined) { l.scrollLeft = sx; l.scrollTop = sy; } else { const m = r.notas.length ? r.notas.reduce((a, n) => a + n.n, 0) / r.notas.length : 62; l.scrollTop = (127 - m) * PN.alto - l.clientHeight / 2 + 40; }
  infoNotas(r, p);
}
function infoNotas(r, p) {
  p ??= buscaR(r.id)[1]; const ns = r.notas.filter(n => E.selN.has(n.id));
  $('#editor .ptit').innerHTML = `<b>${ns.length ? (ns.length === 1 ? 'One note selected' : ns.length + ' notes') + acorde(ns) : esc(r.nombre)}</b><small>on Track ${esc(p.nombre)}</small>`;
  const v = ns.length ? Math.round(ns.reduce((a, n) => a + n.v, 0) / ns.length) : 80; $('#pvel').innerHTML = desl('vel', 'Velocity', v, 1, 127);
  const s = new Set(ns.map(n => n.n)); for (const t of $$('.tec')) t.classList.toggle('on', s.has(+t.dataset.tec)); for (const x of $$('.nota')) x.classList.toggle('sel', E.selN.has(x.dataset.nota));
}
const notasSel = r => r.notas.filter(n => E.selN.has(n.id));
AC.pq = (el, e) => menuValores(el, e, VALORES_Q.slice(2), PN.q, v => { PN.q = v; renderEditor(); });
AC.aplicarQ = () => { const [r, p] = buscaR(E.ed || ''); if (!r?.notas) return; guardar(); const viejo = new Map(r.notas.map(n => [n.id, n.b])), ns = E.selN.size ? notasSel(r) : r.notas; cuantizar(ns, PN.q, PN.fuerza / 100, PN.swing); renderEditor(); refrescarReg(r, p); for (const n of ns) { const d = viejo.get(n.id) - n.b; if (Math.abs(d) > .005) anima($(`[data-nota="${n.id}"]`), [{ transform: `translateX(${d * E.pz}px)` }, { transform: 'none' }], 260, MUELLE); } };
AC.herPiano = (el, e) => abrirMenu([['puntero', 'Pointer Tool'], ['lapiz', 'Pencil Tool'], ['borrador', 'Eraser Tool']].map(([k, t]) => ({ t, ico: k, marca: PN.her === k, ok: () => { PN.her = k; renderEditor(); } })), { ancla: el, e });
AC.menuPiano = (el, e) => abrirMenu([{ t: 'Select All', k: 'Ctrl A', ok: () => selTodo() }, { t: 'Quantize', k: 'Q', ok: () => AC.aplicarQ() }, '-', { t: 'Humanize', ok: () => { const [r, p] = buscaR(E.ed); guardar(); (E.selN.size ? notasSel(r) : r.notas).forEach(n => { n.b = Math.max(0, n.b + (Math.random() - .5) * .06); n.v = lim(Math.round(n.v + (Math.random() - .5) * 24), 1, 127); }); renderEditor(); refrescarReg(r, p); } }, { t: 'Transpose Up 1 Octave', k: 'Shift Alt ↑', ok: () => transponer(12) }, { t: 'Transpose Down 1 Octave', k: 'Shift Alt ↓', ok: () => transponer(-12) }, '-', { t: 'Delete', k: 'Delete', no: !E.selN.size, ok: () => borrarNotas() }], { ancla: el, e });
function transponer(d) { const [r, p] = buscaR(E.ed || ''); if (!r?.notas) return; const ns = notasSel(r); if (!ns.length) return aviso('Select notes first'); guardar(); ns.forEach(n => n.n = lim(n.n + d, 0, 127)); renderEditor(); refrescarReg(r, p); }
function borrarNotas() { const [r, p] = buscaR(E.ed || ''); if (!r?.notas || !E.selN.size) return; guardar(); for (const i of E.selN) { const el = $(`[data-nota="${i}"]`); if (el) salir(el, [{ opacity: 1, transform: 'none' }, { opacity: 0, transform: 'scale(.7)' }], 140, 'ease-out'); } r.notas = r.notas.filter(n => !E.selN.has(n.id)); E.selN.clear(); infoNotas(r, p); refrescarReg(r, p); }
PD.desl = (el, e) => {
  const { k } = el.dataset, a = +el.dataset.a, b = +el.dataset.b, rc = el.getBoundingClientRect(), [r, p] = buscaR(E.ed || ''); let g0; if (k === 'vel') { guardar(); g0 = notasSel(r).map(n => [n, n.v]); } const ini = lim((e.clientX - rc.left) / rc.width, 0, 1), base = g0?.length ? g0.reduce((s, [, v]) => s + v, 0) / g0.length : 0;
  const pon = ev => {
    const t = lim((ev.clientX - rc.left) / rc.width, 0, 1), v = Math.round(a + (b - a) * t); el.style.setProperty('--p', t); const n = el.parentElement.querySelector('b'); if (n) n.textContent = v;
    if (k === 'pz') { E.pz = v; $('.pco').style.setProperty('--z', v); pintarCabezal(); } else if (k === 'vel') { g0.forEach(([q, v0]) => { q.v = lim(Math.round(v0 + v - base), 1, 127); const x = $(`[data-nota="${q.id}"]`); x.style.setProperty('--h', Math.round(215 - q.v / 127 * 215)); $('i', x).style.width = `calc((100% - 6px)*${q.v / 127})`; }); } else if (k === 'zh') zoomA(4 * Math.pow(55, t)); else if (k === 'zv') ponerAlto(20 + 160 * t); else PN[k] = v;
  }; pon(e); arrastrar(e, { mover: (x, y, ev) => pon(ev), soltar: () => { if (k === 'vel' && r) refrescarReg(r, p); } });
};
PD.png = (el, e) => {
  if (e.button) return; E.foco = 'editor'; pintarFoco(); const [r, p] = buscaR(E.ed), rc = el.getBoundingClientRect(), bd = ev => (ev.clientX - rc.left) / Z / E.pz, nd = ev => 127 - Math.floor((ev.clientY - rc.top) / Z / PN.alto), aj = v => E.ajusteOn ? Math.round(v * 4) / 4 : v;
  const nEl = e.target.closest('.nota'), her = e.ctrlKey ? 'lapiz' : PN.her;
  if (nEl) {
    const n = r.notas.find(x => x.id === nEl.dataset.nota); if (her === 'borrador') { E.selN = new Set([n.id]); return borrarNotas(); }
    if (e.shiftKey) { E.selN.has(n.id) ? E.selN.delete(n.id) : E.selN.add(n.id); return infoNotas(r, p); } if (!E.selN.has(n.id)) { E.selN = new Set([n.id]); infoNotas(r, p); }
    const q = nEl.getBoundingClientRect(), borde = e.clientX > q.right - Math.min(7 * Z, q.width / 3), prev = foto(), ns = notasSel(r).map(x => [x, { ...x }]); let hecho = false, copia = false, sombras = [];
    return arrastrar(e, {
      umbral: 3, cursor: borde ? 'ew-resize' : 'grabbing', mover: (dx, dy, ev) => {
        if (!hecho) { hecho = true; historia.push(prev); futuro.length = 0; if (!borde) sombras = ns.map(([x]) => { const s = $(`[data-nota="${x.id}"]`).cloneNode(true); s.removeAttribute('data-nota'); s.classList.add('sombra'); el.append(s); return s; }); }
        copia = !borde && !!ev.altKey; document.body.classList.toggle('copiando', copia); const db = Math.max(aj(n.b * 0 + dx / E.pz), -Math.min(...ns.map(([, o]) => o.b))), dn = -Math.round(dy / PN.alto);
        for (const [x, o] of ns) { if (borde) x.d = Math.max(.0625, o.d + aj(dx / E.pz)); else { x.b = o.b + db; x.n = lim(o.n + dn, 0, 127); } const t = $(`[data-nota="${x.id}"]`); t.style.setProperty('--i', x.b - r.off); t.style.setProperty('--d', x.d); t.style.top = (127 - x.n) * PN.alto + 'px'; }
        sombras.forEach(s => s.classList.toggle('copia', copia)); el.style.setProperty('--fila', borde ? -99 : 127 - n.n); el.classList.add('mueve'); const o = ns.find(([x]) => x === n)[1], b = nEl.getBoundingClientRect();
        burbuja(filasB(borde ? 'Change Length:' : copia ? 'Copy Note:' : 'Move Note:', [['Position', posTxt(r.ini + n.b - r.off)], ['Length', posTxt(n.d, true), '', borde], ['Note', nomNota(n.n), n.n - o.n ? (n.n > o.n ? '+' : '−') + Math.abs(n.n - o.n) : '', !borde]]), b.right + 12 * Z, b.bottom + 10 * Z);
        const s = new Set(ns.map(([x]) => x.n)); for (const t of $$('.tec')) t.classList.toggle('on', s.has(+t.dataset.tec));
      },
      cancelar: () => { document.body.classList.remove('copiando'); sinBurbuja(); ns.forEach(([x, o]) => Object.assign(x, o)); if (hecho) historia.pop(); renderEditor(); el.classList.remove('mueve'); },
      soltar: () => { document.body.classList.remove('copiando'); sinBurbuja(); if (!hecho) return; if (copia) ns.forEach(([, o]) => r.notas.push({ ...o, id: uid() })); renderEditor(); refrescarReg(r, p); },
    });
  }
  if (her === 'lapiz' || e.detail === 2) {
    guardar(); const ult = r.notas.find(x => E.selN.has(x.id)), n = nota(Math.max(0, Math.floor(bd(e) * 4) / 4) + r.off, ult?.d ?? .5, nd(e), ult?.v ?? 80), d0 = n.d; r.notas.push(n); E.selN = new Set([n.id]);
    el.insertAdjacentHTML('beforeend', notaHTML({ ...n, b: n.b - r.off })); const x = el.lastElementChild; anima(x, [{ transform: 'scale(.6)', opacity: 0 }, { transform: 'none', opacity: 1 }], 220, MUELLE); infoNotas(r, p);
    return arrastrar(e, { umbral: 4, cursor: 'ew-resize', mover: dx => { n.d = Math.max(.25, aj(d0 + dx / E.pz)); x.style.setProperty('--d', n.d); }, soltar: () => refrescarReg(r, p) });
  }
  const antes = new Set(e.shiftKey ? E.selN : []); E.selN = new Set(antes); infoNotas(r, p); const x0 = (e.clientX - rc.left) / Z, y0 = (e.clientY - rc.top) / Z, d = document.createElement('div'); d.className = 'rect';
  arrastrar(e, { umbral: 3, mover: (dx, dy) => { if (!d.isConnected) el.append(d); const a = Math.min(x0, x0 + dx), t = Math.min(y0, y0 + dy), w = Math.abs(dx), h = Math.abs(dy); d.style.cssText = `left:${a}px;top:${t}px;width:${w}px;height:${h}px`; E.selN = new Set(antes); for (const n of r.notas) { const l = (n.b - r.off) * E.pz, y = (127 - n.n) * PN.alto; if (l < a + w && l + n.d * E.pz > a && y < t + h && y + PN.alto > t) E.selN.add(n.id); } infoNotas(r, p); }, soltar: () => { if (d.isConnected) salir(d, [{ opacity: 1 }, { opacity: 0 }], 130, 'ease-out'); } });
};

function renderPatron(c, r, p) {
  c.dataset.reg = r.id; const modo = PN.modoPat || 'On/Off';
  c.innerHTML = barraEd(['Step Sequencer', 'Piano Roll', 'Score'], 'Step Sequencer', `<div class="pbar"><span class="pinfo"><b>${esc(r.nombre)}</b> · 16 Steps · /16</span><span class="hueco"></span><span class="grupo seg">${['On/Off', 'Velocity / Value'].map(m => `<button class="${m === modo ? 'on' : ''}" data-ac="modoPat" data-v="${m}">${m}</button>`).join('')}</span><span class="hueco"></span></div>`) +
    `<div class="scu" data-modo="${modo}">${r.pat.filas.map((f, i) => `<div class="sfil" style="--e:${f.col}"><div class="scab">${ico(f.ic)}<span>${f.n}</span><button data-ac="giraPat" data-f="${i}" data-d="-1" data-ay="Rotate Left">${ico('derecha', 'izq')}</button><button data-ac="giraPat" data-f="${i}" data-d="1" data-ay="Rotate Right">${ico('derecha')}</button><button data-ac="borraPat" data-f="${i}" data-ay="Clear Row">${ico('borrador')}</button></div><div class="spas" data-pd="pasos" data-f="${i}">${f.pasos.map((v, k) => `<i class="${v ? 'on' : ''}" data-p="${k}" style="--v:${v / 127}"><b>${v || ''}</b></i>`).join('')}</div></div>`).join('')}</div>`;
}
AC.modoPat = el => { PN.modoPat = el.dataset.v; renderEditor(); };
AC.giraPat = el => { const [r, p] = buscaR(E.ed), f = r.pat.filas[el.dataset.f]; guardar(); +el.dataset.d > 0 ? f.pasos.unshift(f.pasos.pop()) : f.pasos.push(f.pasos.shift()); renderEditor(); refrescarReg(r, p); };
AC.borraPat = el => { const [r, p] = buscaR(E.ed); guardar(); r.pat.filas[el.dataset.f].pasos.fill(0); renderEditor(); refrescarReg(r, p); };
PD.pasos = (el, e) => { // pulsar y arrastrar pinta o borra varios pasos
  const [r, p] = buscaR(E.ed), f = r.pat.filas[el.dataset.f], i0 = e.target.closest('i'); if (!i0) return; E.foco = 'editor'; pintarFoco(); guardar(); const vel = PN.modoPat === 'Velocity / Value', k0 = +i0.dataset.p, on = !f.pasos[k0], v0 = f.pasos[k0];
  const pon = (i, v) => { if (f.pasos[i] === v) return; f.pasos[i] = v; const x = el.children[i]; x.classList.toggle('on', !!v); x.style.setProperty('--v', v / 127); $('b', x).textContent = v || ''; if (!vel) anima(x, [{ transform: 'scale(.86)' }, { transform: 'none' }], 240, MUELLE); };
  if (!vel) pon(k0, on ? 96 : 0); arrastrar(e, { cursor: vel ? 'ns-resize' : 'pointer', mover: (dx, dy, ev) => { if (vel) { if (v0) pon(k0, lim(Math.round(v0 - dy), 1, 127)); return; } const rc = el.getBoundingClientRect(), k = lim(Math.floor((ev.clientX - rc.left) / rc.width * 16), 0, 15); pon(k, on ? f.pasos[k] || 96 : 0); }, soltar: () => refrescarReg(r, p) });
};
function renderAudio(c, r, p) {
  c.dataset.reg = r.id; c.innerHTML = barraEd(['Track', 'File', 'Smart Tempo'], 'Track', `<div class="pbar"><span class="pinfo"><b>${esc(r.nombre)}</b> · ${posTxt(r.dur + r.bucle, true)}</span></div>`) + `<div class="aed"><div class="aond"><canvas></canvas><div class="pcab" id="pcab"></div></div></div>`;
  const cv = $('canvas', c), w = cv.parentElement.clientWidth; dibujarRegion(cv, r, { w, h: cv.parentElement.clientHeight, color: tono(p).cn });
}

// ---------- Smart Controls ----------
const NOMS = ['Low', 'High', 'Compression', 'Presence', 'Ambience', 'Delay', 'Drive', 'Output'];
function renderSmart() { const p = pistaSel(); $('#smart').innerHTML = `<div class="etabs"><span class="grupo seg"><button class="on">Controls</button><button data-ac="eqSmart">Channel EQ</button></span></div><div class="smc" style="${varsColor(p.color)}"><div class="smt">${ico(p.icono)}<b>${esc(p.nombre)}</b></div><div class="smp">${NOMS.map((n, i) => `<div class="smk">${perillaHTML('smart', p, i, 'gran')}<b class="kval">${p.smart[i]}</b><span>${n}</span></div>`).join('')}</div></div>`; }
AC.eqSmart = el => { const p = pistaSel(); let f = p.fx.find(x => x.n === 'Channel EQ'); if (!f) f = ponerFx(p, 'Channel EQ'); abrirPlugin(f, p, el); };

// ---------- Panel derecho ----------
const DER = { evento: 'Event' };
function renderDerecha() {
  const c = $('#derecha .pin'); if (!E.derecha) return;
  if (E.derecha === 'listas') {
    const tabs = ['Event', 'Marker', 'Tempo', 'Signature'], t = DER.evento;
    let f = []; if (t === 'Event') f = visibles().flatMap(p => p.regiones.map(r => [r.ini, r.nombre, numP(p), posTxt(r.dur + r.bucle, true), r.id])).sort((a, b) => a[0] - b[0]); else if (t === 'Marker') f = E.marcadores.map(([b, n]) => [b, n, '', '']); else if (t === 'Tempo') f = [[0, coma(E.bpm, 4), '', '']]; else f = [[0, '4/4', '', '']];
    c.innerHTML = `<div class="etabs"><span class="grupo seg">${tabs.map(x => `<button class="${x === t ? 'on' : ''}" data-ac="tabLista" data-v="${x}">${x}</button>`).join('')}</span></div><div class="tabla"><div class="tcab"><span>Position</span><span>Name</span><span>Track</span><span>Length</span></div>${f.map(x => `<div class="tfil${E.selR.has(x[4]) ? ' on' : ''}" data-ac="irA" data-b="${x[0]}" data-r="${x[4] || ''}"><span>${posTxt(x[0])}</span><span>${esc(x[1])}</span><span>${x[2]}</span><span>${x[3]}</span></div>`).join('')}</div>`;
  } else if (E.derecha === 'notes') c.innerHTML = `<div class="etabs"><span class="grupo seg"><button class="on">Project</button><button data-ac="tabNo" data-v="Track">Track</button></span></div><div class="blocn" contenteditable spellcheck="false">${NOTAS_PROYECTO}</div>`;
  else { const as = E.pistas.flatMap(p => p.regiones.filter(r => r.tipo === 'audio').map(r => [r, p])); c.innerHTML = `<div class="etabs"><span class="grupo seg"><button class="on">Project</button><button data-ac="tabNo" data-v="All Files">All</button></span></div><div class="arch">${as.map(([r, p]) => `<div class="afil" data-ac="irA" data-b="${r.ini}" data-r="${r.id}"><canvas data-a="${r.id}"></canvas><span>${esc(r.nombre)}.wav<small>48 kHz · 24 bits · ${E.bpm} ppm</small></span></div>`).join('')}</div>`; for (const v of $$('[data-a]', c)) { const [r, p] = buscaR(v.dataset.a); dibujarRegion(v, { ...r, bucle: 0 }, { w: 74, h: 30, color: tono(p).ci }); } }
}
AC.tabLista = el => { DER.evento = el.dataset.v; renderDerecha(); };
AC.irA = el => { irA(+el.dataset.b); if (el.dataset.r) { selReg([el.dataset.r]); } mostrar(+el.dataset.b); };

// ---------- Ventanas de plugin ----------
let zPlug = 10;
function abrirPlugin(f, p, origen) {
  let w = $(`.plug[data-plug="${f.id}"]`); if (w) { if (E.plugOcultos) alternarPlugins(); activarPlug(w); return anima(w, [{ transform: 'scale(1.015)' }, { transform: 'none' }], 200, MUELLE); }
  if (E.plugOcultos) alternarPlugins();
  const eq = /(Channel|Single Band) EQ$/.test(f.n), n = $$('.plug').length; w = document.createElement('div'); w.className = 'plug' + (eq ? ' peq' : ''); w.dataset.plug = f.id; w.setAttribute('role', 'dialog'); w.setAttribute('aria-label', f.n);
  w.innerHTML = `<div class="ptop" data-pd="plugMover"><button class="luz roja" data-ac="plugCerrar" aria-label="Close"></button><b>${esc(p.nombre)}</b>${ico('enlace')}</div><div class="pher"><button class="pon${f.on ? ' on' : ''}" data-ac="plugOn" aria-label="Power">${ico('encendido')}</button><button class="desp" data-ac="plugPre">Manual${ico('sube_baja')}</button><span class="hueco"></span><span class="grupo"><button data-ac="plugCmp">Compare</button></span><span class="grupo"><button data-ac="tabNo" data-v="Copy Setting">Copy</button><button data-ac="tabNo" data-v="Paste Setting">Paste</button></span></div><div class="pvis">${eq ? eqHTML(f) : `<div class="gen">${['Input', 'Threshold', 'Amount', 'Time', 'Color', 'Mix'].map((t, i) => `<div class="smk">${perillaHTML('plug', p, f.id + ':' + i, 'gran')}<b class="kval">${KN.plug.get(p, f.id + ':' + i)}</b><span>${t}</span></div>`).join('')}</div>`}</div><div class="ppie">${esc(f.n)}</div>`;
  $('#capasPlug').append(w); const W = innerWidth / Z, H = innerHeight / Z; w.style.left = lim(W / 2 - w.offsetWidth / 2 + n * 26, 10, W - w.offsetWidth - 10) + 'px'; w.style.top = lim(H * .26 + n * 26, 60, Math.max(60, H - w.offsetHeight - 10)) + 'px'; activarPlug(w); w.classList.toggle('apagado', !f.on);
  // Nace de la ranura pulsada
  if (origen) { const o = origen.getBoundingClientRect(), r = w.getBoundingClientRect(); w._o = [(o.left + o.width / 2 - r.left - r.width / 2) / Z, (o.top + o.height / 2 - r.top - r.height / 2) / Z]; }
  const [x, y] = w._o || [0, 20]; anima(w, [{ opacity: 0, transform: `translate(${x * .35}px,${y * .35}px) scale(.8)` }, { opacity: 1, offset: .45 }, { opacity: 1, transform: 'none' }], 320, MUELLE_SUAVE);
}
function activarPlug(w) { for (const x of $$('.plug')) x.classList.toggle('activa', x === w); w.style.zIndex = ++zPlug; }
AC.plugCerrar = el => { const w = el.closest('.plug'), [x, y] = w._o || [0, 0]; w.style.pointerEvents = 'none'; w.removeAttribute('data-plug'); salir(w, [{ opacity: 1, transform: 'none' }, { opacity: 0, transform: `translate(${x * .2}px,${y * .2}px) scale(.88)` }], 180, 'cubic-bezier(.4,0,1,1)'); };
AC.plugOn = el => { const w = el.closest('.plug'), [f] = buscaFx(w.dataset.plug); f.on = !f.on; el.classList.toggle('on', f.on); w.classList.toggle('apagado', !f.on); reCanales(); };
AC.plugCmp = el => el.classList.toggle('on');
AC.plugPre = (el, e) => abrirMenu([{ t: 'Manual', marca: true }, '-', { t: 'Soft', marca: false }, { t: 'Bright', marca: false }, { t: 'Aggressive', marca: false }, '-', { t: 'Save As…', marca: false }], { ancla: el, e });
PD.plugMover = (el, e) => { if (e.target.closest('button')) return; const w = el.closest('.plug'), x = w.offsetLeft, y = w.offsetTop; w._o = null; arrastrar(e, { mover: (dx, dy) => { w.style.left = lim(x + dx, 60 - w.offsetWidth, innerWidth / Z - 60) + 'px'; w.style.top = Math.max(30, y + dy) + 'px'; } }); };
function alternarPlugins() { const ws = $$('.plug'); if (!ws.length) return aviso('There are no open plug-in windows'); E.plugOcultos = !E.plugOcultos; const o = E.plugOcultos; $('#capasPlug').classList.toggle('ocultos', o); ws.forEach((w, i) => { const c = [{ opacity: 1, transform: 'none', visibility: 'visible' }, { opacity: 0, transform: 'scale(.95)', visibility: 'visible' }]; anima(w, o ? c : c.reverse(), o ? 140 : 220, o ? 'ease-in' : SALIDA, { delay: i * 25 * LENTO, fill: 'backwards' }); }); }
const COL_EQ = ['#e2574c', '#ef8d3a', '#e8c93a', '#5dcf5a', '#3fc6c0', '#4a94f5', '#8f6af0', '#dd5fc8'];
function eqHTML(f) { f.eq ??= bandasIni(); const W = 620, H = 250; return `<svg class="eqs" viewBox="0 0 ${W} ${H}"><g class="rej">${[50, 100, 200, 500, 1000, 2000, 5000, 10000].map(q => `<path d="M${xF(q) * W} 0V${H}"/><text x="${xF(q) * W + 3}" y="${H - 5}">${q >= 1000 ? q / 1000 + 'k' : q}</text>`).join('')}${[-12, -6, 0, 6, 12].map(g => `<path class="${g ? '' : 'cero'}" d="M0 ${H / 2 - g / 18 * H / 2}H${W}"/><text x="${W - 22}" y="${H / 2 - g / 18 * H / 2 - 3}">${g > 0 ? '+' : ''}${g}</text>`).join('')}</g><path class="espec"/><path class="ef" d="${curvaEq(f.eq, W, H, 160)}V${H}H0z"/><path class="el" d="${curvaEq(f.eq, W, H, 160)}"/>${f.eq.map((b, i) => `<circle data-pd="banda" data-b="${i}" cx="${xF(b.f) * W}" cy="${H / 2 - b.g / 18 * H / 2}" r="8" style="--e:${COL_EQ[i]}"/>`).join('')}</svg><div class="eqv">${f.eq.map((b, i) => `<div style="--e:${COL_EQ[i]}"><b>${b.f >= 1000 ? coma(b.f / 1000) + ' kHz' : Math.round(b.f) + ' Hz'}</b><span>${b.g > 0 ? '+' : ''}${coma(b.g)} dB</span></div>`).join('')}</div>`; }
PD.banda = (el, e) => { const w = el.closest('.plug'), [f] = buscaFx(w.dataset.plug), b = f.eq[el.dataset.b], o = { ...b }, k = 620 / ($('.eqs', w).getBoundingClientRect().width / Z); guardar(); arrastrar(e, { cursor: 'grabbing', mover: (dx, dy) => { b.f = fX(lim(xF(o.f) + dx * k / 620, 0, 1)); b.g = lim(o.g - dy * k / 125 * 18, -17, 17); $('.pvis', w).innerHTML = eqHTML(f); }, soltar: reCanales }); };

// ---------- Diálogos ----------
function dialogo(html, clase = '') {
  cerrarMenus(true); const v = document.createElement('div'); v.className = 'velo'; v.innerHTML = `<div class="dia ${clase}" role="dialog" aria-modal="true">${html}</div>`; $('#capas').append(v); const d = v.firstElementChild;
  anima(v, [{ backgroundColor: '#17171700' }, { backgroundColor: '#171717a6' }], 220, 'ease-out'); anima(d, [{ opacity: 0, transform: 'scale(.92) translateY(10px)' }, { opacity: 1, offset: .5 }, { opacity: 1, transform: 'none' }], 340, MUELLE);
  E.dia = { v, cerrar: () => { E.dia = null; v.style.pointerEvents = 'none'; anima(d, [{ opacity: 1, transform: 'none' }, { opacity: 0, transform: 'scale(.97)' }], 150, 'ease-in', { fill: 'forwards' }); salir(v, [{ backgroundColor: '#171717a6' }, { backgroundColor: '#17171700' }], 180, 'ease-in'); } };
  $('.prim', d)?.focus(); return d;
}
AC.diaCancelar = () => E.dia?.cerrar();
const TARJ = [['midi', 'MIDI', 'midi', '#35c04f', 'Software Instrument'], ['patron', 'Pattern', 'cuadros', '#7a5cf0', 'Software Instrument'], ['audio', 'Audio', 'onda', '#3d8bff', 'Mic or Line']];
function dialogoPista() {
  let t = 'midi', n = 1; const d = dialogo(`<h2>Create New Track</h2><div class="tarjs">${TARJ.map(([k, a, i, c, s]) => `<button class="tarj" data-t="${k}" style="--e:${c}"><i>${ico(i)}</i><b>${a}</b><span>${s}</span></button>`).join('')}</div><div class="dfil"><label>Number of tracks to create:</label><span class="paso"><button data-m="-1" aria-label="Less">−</button><b>1</b><button data-m="1" aria-label="More">+</button></span></div><div class="dpie"><button class="bot" data-ac="diaCancelar">Cancel</button><button class="bot prim">Create</button></div>`, 'crear');
  const pinta = () => { for (const x of $$('.tarj', d)) x.classList.toggle('on', x.dataset.t === t); $('.paso b', d).textContent = n; }; pinta();
  d.onclick = e => { const a = e.target.closest('[data-t]'), m = e.target.closest('[data-m]'); if (a) t = a.dataset.t; if (m) n = lim(n + +m.dataset.m, 1, 16); pinta(); if (e.target.closest('.prim')) { E.dia.cerrar(); for (let i = 0; i < n; i++) nuevaPista(t === 'audio' ? 'audio' : 'midi', t === 'patron' ? 'Pattern' : undefined, t === 'patron' ? { inst: 'Drum Machine Designer', regiones: [pat(0, 4, 'Pattern')] } : {}); } };
  d.ondblclick = e => { if (e.target.closest('.tarj')) $('.prim', d).click(); };
}
function dialogoBounce() {
  const op = (t, v) => `<div class="dfil"><label>${t}</label><button class="desp" data-ops="${v.join('|')}">${v[0]}${ico('sube_baja')}</button></div>`, a = E.ciclo.on ? E.ciclo.a : 0, b = E.ciclo.on ? E.ciclo.b : Math.max(...E.pistas.flatMap(p => p.regiones.map(finR)));
  const d = dialogo(`<h2>Bounce “Untitled 1”</h2><div class="dcol"><div>${op('Destination', ['Uncompressed', 'MP3', 'M4A: AAC'])}<div class="dfil"><label>Start</label><span class="hun">${posTxt(a)}</span></div><div class="dfil"><label>End</label><span class="hun">${posTxt(b)}</span></div>${op('Mode', ['Offline', 'Realtime'])}${op('Normalize', ['Overload Protection Only', 'On', 'Off'])}</div><div>${op('File Type', ['WAVE', 'AIFF'])}${op('Bit Depth', ['24-bit', '16-bit', '32-bit float'])}${op('Sample Rate', ['48 kHz', '44.1 kHz', '96 kHz'])}${op('Dithering', ['None', 'POW-r #1'])}</div></div><div class="dpie"><small>Time ${coma((b - a) * 60 / E.bpm)} s</small><button class="bot" data-ac="diaCancelar">Cancel</button><button class="bot prim">OK</button></div>`, 'bounce');
  d.onclick = e => { const o = e.target.closest('[data-ops]'); if (o) menuValores(o, e, o.dataset.ops.split('|'), o.textContent.trim(), v => o.firstChild.textContent = v); if (e.target.closest('.prim')) { E.dia.cerrar(); aviso('The mockup doesn’t create audio files'); } };
}
AC.bounce = dialogoBounce;
