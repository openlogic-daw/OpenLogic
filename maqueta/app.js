// Transporte, pantalla LCD, regla, menús superiores, atajos y arranque.

// ---------- Paneles ----------
function panel(k) { // laterales y barras
  E[k] = !E[k]; document.body.classList.toggle('con-' + k, E[k]); $(`[data-panel="${k}"]`)?.classList.toggle('on', E[k]);
  if (k === 'ayuda') { plegados.ayuda = false; }
}
let infT;
function inferior(k) { // mezclador, editor o Smart Controls comparten sitio
  const antes = E.inferior; E.inferior = antes === k ? null : k; if (k === 'editor' && !E.ed) E.ed = regsSel()[0]?.[0].id || null;
  clearTimeout(infT); const abre = !!E.inferior; document.body.classList.toggle('con-inferior', abre);
  for (const b of $$('[data-inf]')) b.classList.toggle('on', b.dataset.inf === E.inferior);
  if (abre) {
    for (const x of $$('#inferior .vista')) x.hidden = x.id !== E.inferior; const v = $('#' + E.inferior);
    ({ mezclador: renderMezclador, editor: renderEditor, smart: renderSmart })[E.inferior](); if (antes) anima(v, [{ opacity: 0, transform: 'translateY(8px)' }, { opacity: 1, transform: 'none' }], 200, SALIDA);
    if (E.inferior === 'editor') setTimeout(renderEditor, 300 * LENTO);
    E.foco = E.inferior === 'editor' ? 'editor' : 'mezcla';
  } else { E.foco = 'pistas'; infT = setTimeout(() => { for (const x of $$('#inferior .vista')) x.hidden = true; for (const x of $$('.editando')) x.classList.remove('editando'); }, 280 * LENTO); }
  pintarFoco();
}
function derecha(k) { const a = E.derecha; E.derecha = a === k ? null : k; document.body.classList.toggle('con-derecha', !!E.derecha); for (const b of $$('[data-der]')) b.classList.toggle('on', b.dataset.der === E.derecha); if (E.derecha) { renderDerecha(); if (a) anima($('#derecha .pin'), [{ opacity: 0 }, { opacity: 1 }], 160, 'ease-out'); } }
function pintarFoco() { $('#pistas').classList.toggle('foco', E.foco === 'pistas'); $('#inferior').classList.toggle('foco', E.foco !== 'pistas'); }
function abrirEn(id) { E.ed = id; E.selN.clear(); if (E.inferior !== 'editor') inferior('editor'); else renderEditor(); }
function alternarAuto() { E.auto = !E.auto; if (E.auto && E.fh < 84) { E._fh = E.fh; ponerAlto(88, true); } else if (!E.auto && E._fh) { ponerAlto(E._fh, true); E._fh = 0; } $('#bAuto').classList.toggle('on', E.auto); renderPistas(); for (const a of $$('.auto')) anima(a, [{ opacity: 0 }, { opacity: 1 }], 240, 'ease-out'); }
function alternarGlobales() { E.globales = !E.globales; document.body.classList.toggle('con-globales', E.globales); $('#bGlob')?.classList.toggle('on', E.globales); }

// ---------- Barra de control ----------
const bot = (ic, x, ay, on) => `<button class="${on ? 'on' : ''}" ${x} data-ay="${ay}">${ico(ic)}</button>`;
function barraControl() {
  $('#control').innerHTML = `<div class="caps">${bot('explorador', 'data-panel="explorador"', 'Browser|Shows instruments, effects, presets, and your folders.|B')}${bot('inspector', 'data-panel="inspector"', 'Inspector|Shows region, track, and channel strip parameters.|I', 1)}${bot('ayuda', 'data-panel="ayuda"', 'Quick Help|Describes the item under the pointer.')}${bot('herramientas', 'data-panel="herramientas"', 'Toolbar|Contains buttons for key functions.')}</div>
  <div class="caps">${bot('perilla', 'data-inf="smart"', 'Smart Controls|Shows the main controls for the selected track.|Y')}${bot('faders', 'data-inf="mezclador"', 'Mixer|Shows all channel strips.|X')}${bot('lapiz', 'data-inf="editor"', 'Editors|Shows the editor for the selected region.|E')}</div>
  <span class="hueco"></span>
  <div class="caps trans">${bot('retroceder', 'data-ac="t_atras"', 'Rewind|Moves the playhead back by one bar.|,')}${bot('avanzar', 'data-ac="t_adel"', 'Forward|Moves the playhead forward by one bar.|.')}${bot('inicio', 'data-ac="t_ini" id="bIni"', 'Go to Beginning / Stop|Stops playback, or moves the playhead to the beginning.|Return')}${bot('reproducir', 'data-ac="t_play" id="bPlay"', 'Play|Starts playback from the playhead, cycle area, or marquee selection.|Space')}${bot('grabar', 'data-ac="t_rec" id="bRec"', 'Record|Records on the record-enabled or selected track.|R')}${bot('ciclo', 'data-ac="t_ciclo" id="bCiclo"', 'Cycle|Repeats the cycle area in the ruler.|C', E.ciclo.on)}</div>
  <div id="lcd"></div>
  <div class="caps modos">${bot('reemplazar', 'data-ac="onoff"', 'Replace|New recordings replace existing material.')}${bot('latencia', 'data-ac="onoff"', 'Low Latency Monitoring Mode')}${bot('afinador', 'data-ac="onoff"', 'Tuner')}${bot('solo', 'data-ac="quitaSolo" id="bSolo"', 'Clear/Recall Solo')}</div>
  <div class="caps vio"><button class="on" data-ac="cuenta" data-ay="Count In|Plays one bar before recording starts.|Shift K"><b>1234</b></button>${bot('metronomo', 'data-ac="metro"', 'Metronome Click|Plays a click on each beat.|K', 1)}</div>
  <span class="hueco"></span>
  <div class="mast" data-pd="volH" data-dc="vol0" data-vol="${E.master.id}" style="--v:${dbAPos(E.master.vol)}" data-ay="Master Volume"><i class="cmed" data-med="${E.master.id}"></i><b></b></div>
  <div class="caps">${bot('lista', 'data-der="listas"', 'List Editors|View and edit MIDI events, markers, tempo changes, and signature events.|D')}${bot('notas', 'data-der="notas"', 'Note Pad')}${bot('archivos', 'data-der="archivos"', 'Project Files||O')}</div>`;
}
AC.onoff = el => el.classList.toggle('on');
AC.cuenta = el => el.classList.toggle('on', E.cuenta = !E.cuenta); AC.metro = el => el.classList.toggle('on', E.metro = !E.metro);
AC.quitaSolo = () => { E.pistas.forEach(p => p.s = false); refrescarEstados(); };

// ---------- LCD ----------
const oscuros = (s, n) => `<i>${'0'.repeat(Math.max(0, n - s.length))}</i>${s}`;
function lcdPos(b) { const [c, t, d, k] = posLista(b); return `${oscuros(String(c), 4)} ${t} ${d} ${oscuros(String(k), 3)}`; }
function smpte(b) { const s = b * 60 / E.bpm, h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, q = Math.floor(s % 60), f = Math.floor(s * 25) % 25, u = Math.floor(s * 2000) % 80, z = n => String(n).padStart(2, '0'); return `<i>${z(h)}:</i>${z(m)}:${z(q)}:${z(f)}.${z(u)}`; }
function renderLcd() {
  const l = $('#lcd'); l.className = E.lcd;
  l.innerHTML = E.lcd === 'grande' ? `<div class="lg"><div class="lpos" id="lcdPos"></div><small>bar&nbsp;&nbsp;beat&nbsp;&nbsp;div&nbsp;&nbsp;tick</small></div><div class="lsep"></div><div class="lte" data-pd="tempo"><b id="lcdBpm"></b><small>Tempo</small></div><div class="lsep"></div><div class="lte"><b>4/4</b><small>Emin</small></div>`
    : `<div class="ldos"><span id="lcdSmp"></span><span id="lcdPos"></span></div><div class="lsep"></div><div class="ldos" id="lcdLoc"></div><div class="lsep"></div><div class="lte" data-pd="tempo" data-ay="Tempo|Drag vertically to speed up or slow down the tempo."><b id="lcdBpm"></b><small>Keep Tempo</small></div><div class="lsep"></div><div class="lcomp"><b>4/4</b><span>/16</span></div><div class="lsep"></div><div class="lio"><span id="lcdEnt">No In</span><span>No Out</span></div><div class="lsep"></div><div class="lcpu"><span>CPU<i><u id="cpu"></u></i></span><span>HD<i><u style="width:3%"></u></i></span></div>`;
  l.insertAdjacentHTML('beforeend', `<button class="lfle" data-ac="lcdMenu" aria-label="Choose display mode">${ico('abajo')}</button><div class="lpro"><i id="lcdPro"></i></div>`); lcdFijo(); lcdVivo();
}
function lcdFijo() { $('#lcdBpm').textContent = coma(E.bpm, E.lcd === 'grande' ? 2 : 4); const c = $('#lcdLoc'); if (c) c.innerHTML = `<span>${lcdPos(E.ciclo.a)}</span><span>${lcdPos(E.ciclo.b)}</span>`; }
function lcdVivo() { $('#lcdPos').innerHTML = lcdPos(E.pos); const s = $('#lcdSmp'); if (s) s.innerHTML = smpte(E.pos); $('#lcdPro').style.width = lim(E.pos / 72, 0, 1) * 100 + '%'; }
const lcdA = v => () => { E.lcd = v; cambiaLcd(); };
AC.lcdMenu = (el, e) => abrirMenu([{ t: 'Beats & Project', marca: false }, { t: 'Beats & Project (Large)', marca: E.lcd === 'grande', ok: lcdA('grande') }, { t: 'Beats & Time', marca: false }, { t: 'Beats & Time (Large)', marca: false }, { t: 'Beats', marca: false }, { t: 'Time', marca: false }, { t: 'Custom', marca: E.lcd === 'completo', ok: lcdA('completo') }, '-', { t: 'Customize Control Bar and Display…', marca: false }], { ancla: el, e });
const cambiaLcd = () => { renderLcd(); for (const x of $('#lcd').children) if (!x.matches('.lpro,.lfle')) anima(x, [{ opacity: 0, transform: 'translateY(5px)' }, { opacity: 1, transform: 'none' }], 220, SALIDA); };
PD.tempo = (el, e) => { const v = E.bpm; arrastrar(e, { cursor: 'ns-resize', mover: (x, y, ev) => { E.bpm = lim(v - Math.round(y / 3 * (ev.shiftKey ? .1 : 1) * 10) / 10, 30, 300); lcdFijo(); pintarTempo(); } }); };

// ---------- Regla y pistas globales ----------
const NCOMP = E.total / 4;
function renderArriba() {
  const col = (t, ac) => `<div class="gcab"><span>${t}</span>${ac ? `<button data-ac="${ac}" aria-label="Add to ${t}">+</button>` : t === 'Tempo' ? '<small>170<br>110<br>60</small>' : ''}</div>`;
  $('#arriba').innerHTML = `<div class="rfila"><div class="resq"><button data-ac="nuevaPista" data-ay="Create New Track|Choose the track type and number of tracks.|Alt Ctrl N">${ico('mas')}</button><button data-ac="dupPista" data-ay="New Track with Duplicate Settings|Creates a track with the same settings as the selected track.|Ctrl D">${ico('duplicar')}</button><button id="bGlob" class="${E.globales ? 'on' : ''}" data-ac="globales" data-ay="Global Tracks|Shows arrangement, markers, tempo, signature, and chords.|G">${ico('pistas')}</button><span class="hueco"></span><button data-ac="menuCab" data-ay="Configure Track Header">${ico('configurar')}</button></div>
    <div class="regla" id="regla"><div class="rciclo" data-pd="rciclo"><div id="ciclo"></div></div><div class="rnum">${Array.from({ length: NCOMP }, (_, i) => `<span class="n${i % 8 ? i % 4 ? i % 2 ? '1' : '2' : '4' : '8'}" style="--i:${i * 4}">${i + 1}</span>`).join('')}</div><div class="rtic" data-pd="rtic"></div><div id="tirador"></div></div></div>
  <div class="globales"><div><div class="gf">${col('Arrangement', 'masArr')}<div class="gl">${GLOBALES.arreglo.map(([b, d, n, c]) => `<div class="garr" style="--i:${b};--d:${d};background:${c}">${n}</div>`).join('')}</div></div><div class="gf">${col('Marker', 'masMar')}<div class="gl" id="gMar"></div></div><div class="gf alta">${col('Tempo')}<div class="gl"><div id="gTempo"></div></div></div><div class="gf">${col('Signature', 'masArr')}<div class="gl claro"><span class="gt" style="--i:0">4/4 E min</span></div></div><div class="gf">${col('Chord', 'masArr')}<div class="gl">${Array.from({ length: 16 }, (_, i) => `<div class="gac" style="--i:${i * 4};--d:4">${PROGRESION[i % 4][0]}</div>`).join('')}</div></div></div></div><i class="ph" id="phA"></i>`;
  pintarCiclo(); pintarTempo(); pintarMarcadores();
}
function pintarCiclo() { const c = $('#ciclo'); c.style.cssText = `--i:${E.ciclo.a};--d:${E.ciclo.b - E.ciclo.a}`; $('#regla').classList.toggle('conCiclo', E.ciclo.on); $('#bCiclo').classList.toggle('on', E.ciclo.on); if ($('#lcdLoc')) lcdFijo(); }
function pintarTempo() { $('#gTempo').style.top = (1 - lim((E.bpm - 50) / 130, 0, 1)) * 100 + '%'; }
function pintarMarcadores(nuevo) { $('#gMar').innerHTML = E.marcadores.sort((a, b) => a[0] - b[0]).map(([b, n], i) => `<div class="gmar" data-ac="irA" data-b="${b}" data-r="" style="--i:${b};--d:${(E.marcadores[i + 1]?.[0] ?? 64) - b}">${esc(n)}</div>`).join(''); if (nuevo !== undefined) anima($$('.gmar')[nuevo], [{ transform: 'scaleX(.7)', opacity: 0 }, { transform: 'none', opacity: 1 }], 260, MUELLE); }
AC.masMar = () => { guardar(); const m = [ajustar(E.pos), 'Marker ' + (E.marcadores.length + 1)]; E.marcadores = E.marcadores.filter(x => x[0] !== m[0]); E.marcadores.push(m); E.marcadores.sort((a, b) => a[0] - b[0]); pintarMarcadores(E.marcadores.indexOf(m)); if (E.derecha) renderDerecha(); };
AC.masArr = () => noEsta('Add to this global track'); AC.globales = alternarGlobales; AC.nuevaPista = dialogoPista; AC.dupPista = () => duplicarPista(false);
AC.menuCab = (el, e) => abrirMenu(['Volume', 'Pan', 'Track Icons', 'Track Numbers', 'Record Enable'].map(t => ({ t, marca: !(t in OCULTO), ok: () => { const c = { 'Volume': 'sinVol', 'Pan': 'sinPan', 'Track Icons': 'sinIco', 'Track Numbers': 'sinNum', 'Record Enable': 'sinRI' }[t]; if (t in OCULTO) delete OCULTO[t]; else OCULTO[t] = 1; $('#pistas').classList.toggle(c, t in OCULTO); } })), { ancla: el, e });
const OCULTO = {};
PD.rtic = (el, e) => { if (e.button) return; const f = ev => irA(Math.max(0, ajustar(beatDe(ev)))); f(e); arrastrar(e, { mover: (x, y, ev) => { autoScroll(ev); f(ev); } }); };
PD.rciclo = (el, e) => {
  if (e.button) return; const b0 = beatDe(e), c0 = { ...E.ciclo }, tol = 7 / E.z, dentro = b0 > c0.a - tol && b0 < c0.b + tol, borde = dentro && (Math.abs(b0 - c0.a) < tol ? 'a' : Math.abs(b0 - c0.b) < tol ? 'b' : null);
  arrastrar(e, { umbral: 3, cursor: borde ? 'ew-resize' : dentro ? 'grabbing' : 'crosshair', mover: (x, y, ev) => { autoScroll(ev); const b = Math.max(0, beatDe(ev)); if (borde) { E.ciclo[borde] = ajustar(b); if (E.ciclo.b - E.ciclo.a < .25) E.ciclo[borde] = borde === 'a' ? E.ciclo.b - .25 : E.ciclo.a + .25; } else if (dentro) { const d = Math.max(-c0.a, ajustar(c0.a + b - b0) - c0.a); E.ciclo.a = c0.a + d; E.ciclo.b = c0.b + d; } else { const p = ajustar(b0), q = ajustar(b); if (p !== q) { E.ciclo.a = Math.min(p, q); E.ciclo.b = Math.max(p, q); E.ciclo.on = true; } } pintarCiclo(); }, soltar: act => { if (!act) { E.ciclo.on = !E.ciclo.on; pintarCiclo(); } } });
};

// ---------- Transporte ----------
function irA(b) { E.pos = lim(b, 0, E.total - 1); E._sal = true; pintarCabezal(); lcdVivo(); if (E.auto) valoresAuto(); }
function mostrar(b) { const l = $('#lienzo'), an = l.clientWidth - E.hw, x = b * E.z - l.scrollLeft; if (x < 0 || x > an) tween(l.scrollLeft, Math.max(0, b * E.z - an * .25), 260, v => l.scrollLeft = v); }
function pintarCabezal() {
  const x = `translateX(${E.pos * E.z}px)`; $('#ph').style.transform = x; $('#phA').style.transform = x; $('#tirador').style.transform = x;
  const c = $('#pcab'); if (c && E.ed && E.inferior === 'editor') { const [r] = buscaR(E.ed); if (r) { const d = E.pos - r.ini, l = r.dur + r.bucle, v = d >= 0 && d <= l; c.style.display = v ? '' : 'none'; c.style.transform = `translateX(${r.tipo === 'audio' ? d / l * c.parentElement.clientWidth : (d % r.dur) * E.pz}px)`; } }
}
let ultPaso = -1;
function pasoVivo() { const c = $('#editor .scu'); if (!c || E.inferior !== 'editor') return; const [r] = buscaR(E.ed || ''); const d = E.pos - (r?.ini ?? 0), k = r && E.tocando && d >= 0 && d < r.dur + r.bucle ? Math.floor(d * 4) % 16 : -1; if (k === ultPaso) return; ultPaso = k; for (const x of $$('.vivo', c)) x.classList.remove('vivo'); if (k >= 0) for (const x of $$(`[data-p="${k}"]`, c)) x.classList.add('vivo'); }
function tocar() { if (E.tocando) return parar(); if (E.marq) irA(E.marq.a); else if (E.ciclo.on && (E.pos < E.ciclo.a || E.pos >= E.ciclo.b)) irA(E.ciclo.a); mostrar(E.pos); E.tocando = true; E._t = performance.now(); estadoTrans(); }
function parar() { if (E.grabando) finGrabar(); E.tocando = false; estadoTrans(); }
function estadoTrans() { $('#bPlay').classList.toggle('on', E.tocando); $('#bRec').classList.toggle('on', !!E.grabando); document.body.classList.toggle('grabando', !!E.grabando); $('#bIni').innerHTML = ico(E.tocando ? 'parar' : 'inicio'); }
function grabar() {
  if (E.grabando) { finGrabar(); return estadoTrans(); }
  const p = E.pistas.find(q => q.r && q.tipo !== 'pila') || pistaSel(); if (p.tipo === 'pila') return aviso('Choose a track that isn’t a Track Stack to record');
  guardar(); p.r = true; const r = p.tipo === 'audio' ? aud(E.pos, .01, p.nombre + ' new', p.regiones.at(-1)?.onda || 'voz') : mid(E.pos, .01, p.nombre + ' new', []); r.graba = true; r.max = 999; p.regiones.push(r); E.grabando = { r, p: p.id, n: 0 }; renderPistas(); if (!E.tocando) { E.tocando = true; E._t = performance.now(); } estadoTrans(); mostrar(E.pos);
}
function finGrabar() { const { r, p } = E.grabando; E.grabando = null; delete r.graba; r.max = r.dur; const q = buscaP(p); if (r.dur < .1) q.regiones = q.regiones.filter(x => x !== r); else { const a = E.arrastre; if (a === 'Overlap') E.arrastre = 'No Overlap'; aplicarSolape(new Set([r.id])); E.arrastre = a; E.selR = new Set([r.id]); } renderPistas(); renderInspector(); }
AC.t_play = tocar; AC.t_rec = grabar; AC.t_ini = () => E.tocando ? parar() : (irA(0), mostrar(0)); AC.t_atras = () => { irA(Math.max(0, (Math.ceil(E.pos / 4 - 1e-6) - 1) * 4)); mostrar(E.pos); }; AC.t_adel = () => { irA((Math.floor(E.pos / 4 + 1e-6) + 1) * 4); mostrar(E.pos); }; AC.t_ciclo = () => { E.ciclo.on = !E.ciclo.on; pintarCiclo(); };

// ---------- Bucle principal: cabezal, zoom y medidores ----------
let medidores = null;
function valoresAuto() { for (const p of E.pistas) if (p.auto.length && p.modo !== 'Off') { ponerVol(p, posADb(valorAuto(p, E.pos))); const v = $(`[data-aval="${p.id}"]`); if (v) v.textContent = dbTxt(p.vol) + ' dB'; } }
function nivelCrudo(p) { let v = 0; for (const r of p.regiones) if (!r.muda && E.pos >= r.ini && E.pos < finR(r)) v = Math.max(v, nivelRegion(r, E.pos - r.ini)); return v; }
function tick(t) {
  requestAnimationFrame(tick); const dz = Math.max(0, t - (tick.t || t)); tick.t = t;
  if (Math.abs(E.zObj - E.z) > .02) { // zoom suave hacia el destino
    E.z += (E.zObj - E.z) * (REDUCIDO.matches ? 1 : 1 - Math.exp(-dz / (50 * LENTO))); if (Math.abs(E.zObj - E.z) <= .02) E.z = E.zObj; ponerZ(); if (E.ancla) $('#lienzo').scrollLeft = E.ancla.b * E.z - E.ancla.px; pintarCabezal(); if (E.z === E.zObj) dibujarTodo();
  }
  if (E.tocando) {
    const dt = Math.min(.1, (t - E._t) / 1000); E._t = t; E.pos += Math.max(0, dt) * E.bpm / 60;
    if (E.ciclo.on && !E.grabando && E.pos >= E.ciclo.b && E.pos - dt * E.bpm / 60 < E.ciclo.b) E.pos = E.ciclo.a + (E.pos - E.ciclo.b);
    if (E.pos >= E.total - 1) parar();
    const l = $('#lienzo'), an = l.clientWidth - E.hw, x = E.pos * E.z - l.scrollLeft; if (E.catch && !E._pag && !document.body.classList.contains('arrastrando') && (x > an - 6 || x < -2)) { E._pag = true; tween(l.scrollLeft, Math.max(0, E.pos * E.z - an * .04), 240, v => l.scrollLeft = v, () => E._pag = false); }
    const g = E.grabando; if (g) { g.r.dur = Math.max(.01, E.pos - g.r.ini); if (g.r.tipo === 'midi') while (g.n < g.r.dur * 2) { if (azar(g.n * 3) > .25) g.r.notas.push(nota(g.n / 2, .45, [52, 55, 59, 64, 67][Math.floor(azar(g.n) * 5)], 60 + azar(g.n * 7) * 60 | 0)); g.n++; } const el = $(`#filas [data-reg="${g.r.id}"]`); if (el) { el.style.setProperty('--d', g.r.dur); pintarReg(el); } }
    lcdVivo(); valoresAuto(); pasoVivo(); const cpu = $('#cpu'); if (cpu && (tick.n = (tick.n || 0) + 1) % 20 === 0) cpu.style.width = 18 + Math.random() * 14 + '%';
  } else if (ultPaso >= 0) pasoVivo();
  pintarCabezal(); medir();
}
function medir() {
  if (!medidores) { medidores = new Map(); for (const el of $$('[data-med],[data-medv]')) { const id = el.dataset.med || el.dataset.medv; if (!medidores.has(id)) medidores.set(id, []); medidores.get(id).push(el); } }
  let suma = 0; const caida = p => { const o = E.tocando ? p._in || 0 : 0; p._n = o > (p._n || 0) ? o : (p._n || 0) * .9; if (p._n < .0005) p._n = 0; };
  for (const p of E.pistas) if (p.tipo !== 'pila') { p._in = E.tocando && !calla(p) ? nivelCrudo(p) * Math.pow(10, p.vol / 20) : 0; caida(p); }
  for (const p of E.pistas) if (p.tipo === 'pila') { p._in = Math.sqrt(hijas(p).reduce((s, h) => s + (h._in || 0) ** 2, 0)) * Math.pow(10, p.vol / 20); caida(p); }
  for (const p of E.pistas) if (!p.padre) suma += (p._in || 0) ** 2; suma = Math.sqrt(suma) * .62;
  E.buses.forEach((b, i) => { b._in = Math.sqrt(E.pistas.reduce((s, p) => { const v = p.envios.find(x => x.bus === 'Bus ' + (i + 1)); return s + (v ? ((p._in || 0) * v.n / 127) ** 2 : 0); }, 0)) * Math.pow(10, b.vol / 20); b._n = Math.max(b._in, (b._n || 0) * .965); });
  E.out._in = suma * Math.pow(10, E.out.vol / 20); caida(E.out); E.master._in = E.out._in * Math.pow(10, E.master.vol / 20); caida(E.master);
  for (const [id, els] of medidores) {
    const p = buscaP(id); if (!p) continue; const db = linADb(p._n || 0), n = posMed(Math.min(0, db)); if (p._ult === n && !els.nuevo) continue; p._ult = n; els.nuevo = false;
    for (const el of els) el.style.clipPath = el.dataset.medv ? `inset(${(1 - n) * 100}% 0 0 0)` : `inset(0 ${(1 - n) * 100}% 0 0)`;
    if (E.tocando && db > (p._pico ?? -80)) { p._pico = db; for (const q of $$(`[data-pico="${id}"]`)) { q.textContent = coma(db); q.className = 'pico ' + (db > 0 ? (p === E.out ? 'rojo' : 'nar') : db > -3 ? 'ama' : ''); } }
  }
}

// ---------- Barra de pistas y herramientas ----------
const HERR = [['puntero', 'Pointer Tool', 'T'], ['lapiz', 'Pencil Tool', 'P'], ['borrador', 'Eraser Tool', 'E'], ['texto', 'Text Tool', '⇧T'], ['tijeras', 'Scissors Tool', 'I'], ['unir', 'Join Tool', 'J'], ['letraS', 'Solo Tool', 'S'], ['letraM', 'Mute Tool', 'M'], ['lupa', 'Zoom Tool', 'Y'], ['fundido', 'Fade Tool', 'A'], ['autocurva', 'Automation Curve Tool', 'W'], ['marquee', 'Marquee Tool', 'R'], ['ganancia', 'Gain Tool', 'G']];
const menuHerr = cual => HERR.map(([k, t, l]) => ({ t, k: l, tecla: l, ico: k, marca: E[cual] === k, ok: () => { E[cual] = k; barraPistas(); if (k === 'autocurva' && !E.auto) alternarAuto(); } }));
let raton = { x: 600, y: 400 }; addEventListener('pointermove', e => { raton = { x: e.clientX, y: e.clientY }; }, true);
function barraPistas() {
  $('#pbarra').innerHTML = `<span class="grupo"><button data-ac="tabNo" data-v="Leave Folder" class="tenue">${ico('subir')}</button></span><span class="grupo">${['Edit', 'Functions', 'View'].map((t, i) => `<button data-ac="menuP" data-m="${i}">${t}${ico('abajo')}</button>`).join('')}</span>
  <span class="grupo"><button data-ac="tabNo" data-v="Live Loops" data-ay="Live Loops">${ico('rejilla')}</button><button class="on" data-ay="Tracks">${ico('pistas')}</button></span><span class="grupo"><button id="bAuto" class="${E.auto ? 'on' : ''}" data-ac="auto" data-ay="Automation|Shows automation curves on the tracks.|A">${ico('automatizacion')}</button><button data-ac="tabNo" data-v="Flex" data-ay="Flex">${ico('flex')}</button></span><span class="grupo"><button class="${E.catch ? 'on' : ''}" data-ac="catch" data-ay="Catch Playhead|The view follows the playhead during playback.">${ico('catch')}</button></span>
  <span class="hueco"></span><span class="grupo"><button data-ac="her1" data-ay="Left-click Tool|Press T to open the Tool menu at the pointer.|T">${ico(E.her1)}${ico('abajo', 'chi')}</button><button data-ac="her2" data-ay="Ctrl-click Tool|Active while you hold down Ctrl.">${ico(E.her2)}${ico('abajo', 'chi')}</button></span>
  <span class="eti">Snap:</span><span class="grupo jun"><button class="pow${E.ajusteOn ? ' on' : ''}" data-ac="ajOn" data-ay="Snap">${ico('encendido')}</button><button class="desp" style="width:150px" data-ac="ajuste2">${E.ajuste}${ico('sube_baja')}</button></span><span class="eti arr">Drag:</span><span class="grupo jun arr"><button class="desp" style="width:158px" data-ac="arrastre">${E.arrastre}${ico('sube_baja')}</button></span>
  <span class="grupo"><button class="${E.ondaZoom > 1 ? 'on' : ''}" data-ac="ondaZ" data-ay="Waveform Zoom|Enlarges waveforms without changing the level.">${ico('onda')}</button></span><span class="grupo"><button data-ac="autoV" data-ay="Vertical Auto Zoom">${ico('autov')}</button><button data-ac="autoH" data-ay="Horizontal Auto Zoom||Z">${ico('autoh')}</button></span>
  <span class="deslz">${ico('flechasv')}<div class="desl" id="zv" data-pd="desl" data-k="zv" data-a="0" data-b="1"><i></i></div></span><span class="deslz">${ico('flechash')}<div class="desl" id="zh" data-pd="desl" data-k="zh" data-a="0" data-b="1"><i></i></div></span>`; pintarZoom(); cursores();
}
const curSvg = (k, copia) => { const t = (ICONOS[k] || '').replace(/class="H"/g, 'stroke="#000" fill="none"').replace(/class="h"/g, 'fill="#000" stroke="none"').replace(/class="r"/g, 'fill="#fff" stroke="#000" stroke-width="1"'), s = `<svg xmlns="http://www.w3.org/2000/svg" width="26" height="26" viewBox="0 0 24 24" fill="none" stroke-linecap="round" stroke-linejoin="round"><g stroke="#000" stroke-width="4">${t}</g><g stroke="#fff" stroke-width="1.8">${t}</g></svg>`, [x, y] = { puntero: [8, 4], lapiz: [4, 21], borrador: [9, 19], tijeras: [13, 13], lupa: [11, 11] }[k] || [13, 13]; return `url("data:image/svg+xml,${encodeURIComponent(s)}") ${x} ${y}, default`; };
function cursores() { const h = herrActiva(); $('#pistas').style.setProperty('--curH', h === 'puntero' ? 'default' : h === 'marquee' ? 'crosshair' : h === 'texto' ? 'text' : curSvg(h)); $('#pistas').dataset.her = h; }
AC.her1 = (el, e) => abrirMenu(menuHerr('her1'), { ancla: el, e, clase: 'herr' }); AC.her2 = (el, e) => abrirMenu(menuHerr('her2'), { ancla: el, e, clase: 'herr' });
AC.auto = alternarAuto; AC.catch = el => el.classList.toggle('on', E.catch = !E.catch); AC.ajOn = el => el.classList.toggle('on', E.ajusteOn = !E.ajusteOn);
AC.ajuste2 = (el, e) => menuValores(el, e, ['Smart', '-', 'Bar', 'Beat', 'Division', 'Frames'], E.ajuste, v => { E.ajuste = v; barraPistas(); });
AC.arrastre = (el, e) => menuValores(el, e, ['Overlap', 'No Overlap', 'X-Fade'], E.arrastre, v => { E.arrastre = v; barraPistas(); });
AC.ondaZ = el => { const a = E.ondaZoom, b = a > 1 ? 1 : 1.9; el.classList.toggle('on', b > 1); tween(a, b, 200, v => { E.ondaZoom = v; dibujarTodo(); }); };
AC.autoV = () => { const l = $('#lienzo'); ponerAlto((l.clientHeight - $('#arriba').offsetHeight) / visibles().length, true); }; AC.autoH = teclaZ;
const lista = (...ts) => ts.map(t => t === '-' ? t : { t });
const itDividir = () => [{ t: 'Regions at Playhead', k: 'Alt T', ok: () => dividirEn(E.pos) }, { t: 'Regions at Locators', ok: () => { dividirEn(E.ciclo.a); dividirEn(E.ciclo.b); } }];
const cortar = () => { copiar(); borrarSel(); };
const itEd = () => [{ t: 'Undo', k: 'Ctrl Z', no: !historia.length, ok: deshacer }, { t: 'Redo', k: 'Shift Ctrl Z', no: !futuro.length, ok: rehacer }, { t: 'Undo History…', k: 'Alt Z' }, '-', { t: 'Cut', k: 'Ctrl X', no: !E.selR.size, ok: cortar }, { t: 'Copy', k: 'Ctrl C', no: !E.selR.size, ok: copiar }, { t: 'Paste', k: 'Ctrl V', no: !PORTA.length, ok: pegar }, { t: 'Delete', k: 'Delete', no: !E.selR.size && !E.marq, ok: borrarSel }, '-', { t: 'Select All', k: 'Ctrl A', ok: selTodo }, '-', { t: 'Repeat Once', k: 'Ctrl R', no: !E.selR.size, ok: repetirSel }, { t: 'Repeat Multiple…', no: !E.selR.size }, { t: 'Split', sub: itDividir }, { t: 'Join Regions', k: 'Ctrl J', no: E.selR.size < 2, ok: unirSel }, { t: 'Move', sub: [{ t: 'To Playhead', k: ';', ok: alCabezal }, { t: 'To Recorded Position' }] }];
const nombrarPorPista = () => { guardar(); regsSel().forEach(([x, q]) => x.nombre = q.nombre); renderPistas(); };
const itFun = () => [{ t: 'Mute On/Off', k: 'M', ok: silenciarSel }, { t: 'Loop On/Off', k: 'L', ok: alternarBucle }, '-', { t: 'Name Regions by Track Name', k: 'Shift Alt N', no: !E.selR.size, ok: nombrarPorPista }, { t: 'Set Locators by Selection and Enable Cycle', k: 'U', ok: cicloSel }, '-', { t: 'Remove Silence from Audio Region…' }];
const itVis = () => [{ t: E.globales ? 'Hide Global Tracks' : 'Show Global Tracks', k: 'G', ok: alternarGlobales }, { t: E.auto ? 'Hide Automation' : 'Show Automation', k: 'A', ok: alternarAuto }, '-', { t: 'Catch Playhead', marca: E.catch, ok: () => { E.catch = !E.catch; barraPistas(); } }, '-', { t: 'Configure Track Header…', k: 'Alt H', marca: false, ok: () => AC.menuCab($('[data-ac="menuCab"]')) }];
AC.menuP = (el, e) => abrirMenu([itEd, itFun, itVis][el.dataset.m](), { ancla: el, e });
let PORTA = [];
function copiar() { PORTA = regsSel().map(([r, p]) => ({ r: clona(r), p: p.id })); if (PORTA.length) aviso(PORTA.length === 1 ? 'Region copied' : PORTA.length + ' regions copied'); }
function pegar() { if (!PORTA.length) return; guardar(); const a = Math.min(...PORTA.map(x => x.r.ini)); conFlip(() => { E.selR = new Set(); for (const { r, p } of PORTA) { const q = buscaP(p); if (!q) continue; const c = clona(r, { ini: r.ini - a + E.pos }); q.regiones.push(c); E.selR.add(c.id); } aplicarSolape(E.selR); renderPistas(); renderInspector(); }); }
function selTodo() { if (E.foco === 'editor' && E.ed) { const [r] = buscaR(E.ed); if (r.notas) { E.selN = new Set(r.notas.map(n => n.id)); return infoNotas(r); } } selReg(E.pistas.flatMap(p => p.regiones.map(r => r.id))); }
function cicloSel() { const rs = regsSel(); if (!rs.length) return aviso('Select a region first'); const a0 = { ...E.ciclo }, a = Math.floor(Math.min(...rs.map(([r]) => r.ini)) / 4) * 4, b = Math.ceil(Math.max(...rs.map(([r]) => finR(r))) / 4) * 4; E.ciclo.on = true; tween(0, 1, 220, t => { E.ciclo.a = a0.a + (a - a0.a) * t; E.ciclo.b = a0.b + (b - a0.b) * t; pintarCiclo(); }); }

// ---------- Menús contextuales ----------
CX.pista = (el, e) => {
  const p = buscaP(el.dataset.id); if (!E.selP.has(p.id)) selPista(p.id); const normal = E.pistas.includes(p);
  abrirMenu([{ t: 'New Audio Track', k: 'Alt Ctrl A', ok: () => nuevaPista('audio') }, { t: 'New Software Instrument Track', k: 'Alt Ctrl S', ok: () => nuevaPista('midi') }, { t: 'New Session Player SI Track…' }, { t: 'New External MIDI Track', k: 'Alt Ctrl X' }, { t: 'New Track with Duplicate Settings', k: 'Ctrl D', no: !normal, ok: () => duplicarPista(false) }, { t: 'New Track with Duplicate Settings and Content', k: 'Shift Alt Ctrl D', no: !normal, ok: () => duplicarPista(true) }, '-',
  { t: 'Rename Track', k: 'Shift Return', no: !normal, ok: renPista }, { t: 'Delete Track', k: 'Ctrl Delete', no: !normal, ok: borrarPistas }, { t: 'Delete Unused Tracks' }, '-', { t: 'Create Track Stack…', k: 'Shift Ctrl D', no: !normal || !!p.padre || p.tipo === 'pila', ok: crearPila }, { t: 'Flatten Stack', k: 'Shift Ctrl U', no: p.tipo !== 'pila', ok: deshacerPila }, { t: 'Convert Folder Stack to Summing Stack', no: true }, '-',
  { t: 'Hide Selected Track' }, { t: 'Hide Unselected Track' }, { t: 'Unhide All Tracks', no: true }, { t: 'Toggle Hide View', k: 'H' }, '-',
  { t: 'Assign Track Color…', sub: Object.keys(COLORES).map(c => ({ t: NOMBRE_COLOR[c], punto: COLORES[c].ci, marca: p.color === c, ok: () => { guardar(); [...E.selP].map(buscaP).forEach(q => q.color = c); renderTodo(); } })) }, { t: 'Assign Track Icon…', sub: [['piano', 'Piano'], ['bajo', 'Bass'], ['bateria', 'Drums'], ['bombo', 'Kick'], ['caja', 'Snare'], ['voz', 'Vocals'], ['percusion', 'Percussion'], ['sinte', 'Synth'], ['audio', 'Audio'], ['midi', 'MIDI']].map(([k, t]) => ({ t, ico: k, ok: () => { guardar(); p.icono = k; renderTodo(); } })) }, '-',
  { t: 'Track Header Components', sub: lista('Show Record Enable Buttons', 'Show Input Monitoring Buttons', 'Show Volume Control', 'Show Pan/Send Control') }, { t: 'Configure Track Header…', k: 'Alt H', ok: () => AC.menuCab($('[data-ac="menuCab"]')) }, { t: 'Store User Configuration' }, { t: 'Apply User Configuration' }, { t: 'Revert to Defaults' }, '-', { t: 'Use as Default Patch for ' + (p.tipo === 'audio' ? 'Audio' : 'MIDI') + ' Tracks' }, { t: 'Save as Patch…' }], { x: e.clientX, y: e.clientY, e });
};
function renPista() { const c = $(`#filas [data-fila="${pistaSel().id}"] .cnom`); if (c) DC.renombrar(c); }
function menuPasaje(e, id) {
  if (!E.selR.has(id)) selReg([id]); const [r, p] = buscaR(id);
  abrirMenu([{ t: 'Cut', k: 'Ctrl X', ok: cortar }, { t: 'Copy', k: 'Ctrl C', ok: copiar }, { t: 'Delete', k: 'Delete', ok: borrarSel }, '-', { t: 'Mute On/Off', k: 'M', marca: !!r.muda, ok: silenciarSel }, { t: 'Loop On/Off', k: 'L', marca: !!r.bucle, ok: alternarBucle }, { t: 'Repeat Once', k: 'Ctrl R', marca: false, ok: repetirSel }, '-',
  { t: 'Split', marca: false, sub: itDividir }, { t: 'Join Regions', marca: false, k: 'Ctrl J', no: E.selR.size < 2, ok: unirSel }, { t: 'Quantize', marca: false, no: r.tipo !== 'midi', sub: VALORES_Q.filter(q => q !== '-').slice(1).map(q => ({ t: q, ok: () => { guardar(); cuantizar(r.notas, q); r.q = q; refrescarReg(r, p); renderInspector(); } })) }, '-',
  { t: 'Name and Color', marca: false, sub: [{ t: 'Rename Regions', k: 'Shift N', ok: () => renReg(id) }, { t: 'Name Regions by Track Name', k: 'Shift Alt N', ok: nombrarPorPista }] }, { t: 'Open Editor', k: 'E', marca: false, ok: () => abrirEn(id) }, '-', { t: 'Bounce in Place…', k: 'Ctrl B', marca: false, ok: dialogoBounce }], { x: e.clientX, y: e.clientY, e });
}
function renReg(id) { const [r] = buscaR(id), el = $(`#filas [data-reg="${id}"] .rt span`); if (el) renombrar(el, r.nombre, v => { guardar(); r.nombre = v; renderPistas(); renderInspector(); }); }

// ---------- Menús superiores ----------
const lento = v => { LENTO = v; document.documentElement.style.setProperty('--lento', v); aviso(v === 1 ? 'Animations at normal speed' : `Animations ${v} times slower`); };
const verOcultar = (v, t) => (v ? 'Hide ' : 'Show ') + t;
const MENUS = {
  File: () => [{ t: 'New', k: 'Shift Ctrl N' }, { t: 'New from Template…', k: 'Ctrl N' }, { t: 'Open…', k: 'Ctrl O' }, { t: 'Open Recent', sub: lista('Untitled 1', '-', 'Clear Menu') }, '-',
    { t: 'Close', k: 'Ctrl W' }, { t: 'Close Project', k: 'Alt Ctrl W' }, { t: 'Save', k: 'Ctrl S' }, { t: 'Save As…', k: 'Shift Ctrl S' }, { t: 'Save A Copy As…' }, { t: 'Save as Template…' }, { t: 'Revert to', sub: lista('Last Saved') }, '-',
    { t: 'Project Alternatives', sub: lista('New Alternative…', 'Edit Alternatives…') }, { t: 'Project Management', sub: lista('Clean Up…', 'Consolidate…', 'Rename…') }, { t: 'Project Settings', sub: lista('General…', 'Synchronization…', 'Metronome…', 'Recording…', 'Tuning…', 'Audio…', 'MIDI…', 'Score…', 'Movie…', 'Smart Tempo…', 'Assets…') }, '-',
    { t: 'Page Setup…', no: true }, { t: 'Print…', k: 'Ctrl P', no: true }, '-', { t: 'Movie', sub: lista('Open Movie…', 'Remove Movie') }, '-',
    { t: 'Import', sub: lista('Logic Projects…', 'Audio File…', 'MIDI File…') }, { t: 'Export', sub: lista('Region as Audio File…', 'Track as Audio File…', 'All Tracks as Audio Files…', 'Selection as MIDI File…') }, { t: 'Bounce', sub: [{ t: 'Regions in Place…' }, { t: 'Track in Place…' }, { t: 'Replace All Tracks…' }, { t: 'Project or Section…', k: 'Ctrl B', ok: dialogoBounce }] }, { t: 'Share', sub: lista('AirDrop…', 'Mail…') }],
  Edit: itEd,
  Track: () => [{ t: 'New Tracks…', k: 'Alt Ctrl N', ok: dialogoPista }, { t: 'New Audio Track', k: 'Alt Ctrl A', ok: () => nuevaPista('audio') }, { t: 'New Software Instrument Track', k: 'Alt Ctrl S', ok: () => nuevaPista('midi') }, { t: 'New Session Player SI Track…' }, { t: 'New External MIDI Track', k: 'Alt Ctrl X' }, { t: 'New Track with Duplicate Settings', k: 'Ctrl D', ok: () => duplicarPista(false) }, { t: 'New Track with Duplicate Settings and Content', k: 'Shift Alt Ctrl D', ok: () => duplicarPista(true) }, '-', { t: 'Rename Track', k: 'Shift Return', ok: renPista }, { t: 'Delete Track', k: 'Ctrl Delete', ok: borrarPistas }, { t: 'Delete Unused Tracks' }, '-', { t: 'Create Track Stack…', k: 'Shift Ctrl D', ok: crearPila }, { t: 'Flatten Stack', k: 'Shift Ctrl U', ok: deshacerPila }, '-', { t: verOcultar(E.globales, 'Global Tracks'), k: 'G', ok: alternarGlobales }, { t: 'Configure Track Header…', k: 'Alt H', ok: () => AC.menuCab($('[data-ac="menuCab"]')) }],
  Navigate: () => [{ t: 'Cycle Mode', k: 'C', marca: E.ciclo.on, ok: AC.t_ciclo }, { t: 'Set Locators by Selection and Enable Cycle', k: 'U', marca: false, ok: cicloSel }, '-', { t: 'Go To', marca: false, sub: () => [{ t: 'Beginning', k: 'Return', ok: () => { irA(0); mostrar(0); } }, { t: 'Position…', k: '/' }, '-', ...E.marcadores.map(([b, n]) => ({ t: n, ok: () => { irA(b); mostrar(b); } }))] }, '-', { t: 'Create Marker', k: "Alt '", marca: false, ok: AC.masMar }, { t: 'Open Marker List', marca: false, ok: () => { DER.evento = 'Marker'; E.derecha === 'listas' ? renderDerecha() : derecha('listas'); } }],
  Record: () => [{ t: 'Record', k: 'R', marca: !!E.grabando, ok: grabar }, '-', { t: 'Replace', k: '\\', marca: false }, { t: 'Low Latency Mode', marca: false }, '-', { t: 'Count-in', k: 'Shift K', marca: E.cuenta, ok: () => AC.cuenta($('[data-ac="cuenta"]')) }, { t: 'Metronome Click', k: 'K', marca: E.metro, ok: () => AC.metro($('[data-ac="metro"]')) }, '-', { t: 'Metronome Settings…', marca: false }, { t: 'Recording Settings…', marca: false }],
  Mix: () => [{ t: 'Show Automation', k: 'A', marca: E.auto, ok: alternarAuto }, { t: 'Create Track Automation', marca: false, sub: lista('Create 2 Automation Points at Every Region Border') }, { t: 'Convert Automation', marca: false, no: true, sub: [] }, { t: 'Delete Automation', marca: false, sub: [{ t: 'Delete All Automation on Selected Track', ok: () => { guardar(); [...E.selP].map(buscaP).forEach(p => p.auto = []); renderTodo(); } }, { t: 'Delete All Track Automation', ok: () => { guardar(); E.pistas.forEach(p => p.auto = []); renderTodo(); } }] }, '-',
    { t: 'Move Track Automation with Regions', marca: false, sub: lista('Never', 'Always', 'Ask') }, { t: 'Enable Automation Quick Access', marca: false }, { t: 'Auto Select Automation Parameter in Read Mode', marca: true }, { t: 'Automation Settings…', marca: false }, '-',
    { t: 'Group Settings', k: 'Shift Alt G', marca: false }, { t: 'Groups Active', k: 'Shift G', marca: true }, { t: 'Create Group', marca: false }, { t: 'I/O Labels…', marca: false }, { t: 'I/O Assignments…', marca: false }, { t: 'Pre-Fader Metering', marca: false }, '-',
    { t: 'Search and Add Plug-in…', k: 'Alt Ctrl P', marca: false, ok: () => { const p = pistaSel(); abrirMenu(itemsFx(n => ponerFx(p, n)), { x: innerWidth / 2 - 100, y: innerHeight / 4 }); } }, { t: 'Mastering Assistant…', marca: false }, '-', { t: 'Dolby Atmos…', marca: false }],
  View: () => [['Browser', 'B', 'explorador'], ['Inspector', 'I', 'inspector'], ['Quick Help', '', 'ayuda'], ['Toolbar', '', 'herramientas']].map(([t, k, p]) => ({ t: verOcultar(E[p], t), k, ok: () => panel(p) })).concat('-', [['Smart Controls', 'Y', 'smart'], ['Mixer', 'X', 'mezclador'], ['Editors', 'E', 'editor']].map(([t, k, p]) => ({ t: verOcultar(E.inferior === p, t), k, ok: () => inferior(p) })), '-', [['List Editors', 'D', 'listas'], ['Note Pad', '', 'notas'], ['Project Files', 'O', 'archivos']].map(([t, k, p]) => ({ t: verOcultar(E.derecha === p, t), k, ok: () => derecha(p) })), '-', { t: 'Customize Control Bar and Display…' }, { t: 'Enter Full Screen', k: 'F11', ok: () => document.fullscreenElement ? document.exitFullscreen() : document.documentElement.requestFullscreen?.() }),
  Window: () => [{ t: 'Show/Hide All Plug-in Windows', k: 'V', ok: alternarPlugins }, { t: 'Open Mixer', k: 'Ctrl 2', ok: () => E.inferior === 'mezclador' || inferior('mezclador') }, '-', { titulo: 'Mockup only' }, { t: 'Glass', sub: Object.keys(VIDRIOS).map(t => ({ t, marca: VIDRIO === VIDRIOS[t], ok: () => { VIDRIO = VIDRIOS[t]; vaciarVidrio(); aviso('Glass: ' + t); } })) }, { t: 'Animations', sub: [[1, 'Normal speed'], [3, '3 times slower'], [8, '8 times slower']].map(([v, t]) => ({ t, marca: LENTO === v, ok: () => lento(v) })) }],
  '1\u2009': () => [{ t: 'Lock', marca: false }, { t: 'Duplicate…', marca: false }, { t: 'Rename…', marca: false }, { t: 'Delete', marca: false }, '-', { t: '1  Screenset', marca: true, ok: () => 0 }], // el espacio fino evita que JS mueva el «1» al principio
  Help: () => [{ t: 'Quick Help', marca: E.ayuda, ok: () => panel('ayuda') }, { t: 'Keyboard Shortcuts', k: 'F1', marca: false, ok: dialogoAtajos }],
};
function abrirSuperior(n, e, rapido) { const el = $(`[data-menu="${n}"]`); abrirMenu(MENUS[n](), { ancla: el, claro: true, e, rapido }); }
function moverMenuBarra(d) { const k = Object.keys(MENUS), i = k.indexOf(M.origen.dataset.menu); abrirSuperior(k[(i + d + k.length) % k.length], null, true); activar(M.capas[0], $('.mi:not(.no)', M.capas[0].el), false); }
PD.menuTop = (el, e) => { if (!e.button) abrirSuperior(el.dataset.menu, e); };
addEventListener('pointerover', e => { const el = e.target.closest?.('[data-menu]'); if (el && M.origen?.dataset.menu && M.origen !== el) abrirSuperior(el.dataset.menu, null, true); });
function dialogoAtajos() {
  const g = [['Transport', [['Space', 'Play/Stop'], ['Return', 'Go to Beginning'], ['R', 'Record'], ['C', 'Cycle'], [', .', 'Rewind or forward one bar'], ['K', 'Metronome Click'], ['U', 'Set locators by selection']]], ['Views', [['X', 'Mixer'], ['E  P', 'Editors'], ['Y', 'Smart Controls'], ['B', 'Browser'], ['I', 'Inspector'], ['D  O', 'List Editors, Project Files'], ['A', 'Automation'], ['G', 'Global Tracks'], ['V', 'Show/Hide plug-in windows']]], ['Edit', [['T + letter', 'Choose tool'], ['Ctrl', 'Ctrl-click Tool'], ['Alt + drag', 'Copy'], ['Alt T', 'Split at playhead'], ['Ctrl R  J', 'Repeat, Join'], ['Ctrl Z', 'Undo'], ['Z', 'Zoom to Fit Selection'], ['Alt + scroll', 'Vertical zoom'], ['Shift Alt + scroll', 'Horizontal zoom']]]];
  dialogo(`<h2>Keyboard Shortcuts</h2><div class="dcol tres">${g.map(([t, l]) => `<div><h3>${t}</h3>${l.map(([k, d]) => `<p><kbd>${k}</kbd>${d}</p>`).join('')}</div>`).join('')}</div><div class="dpie"><button class="bot prim" data-ac="diaCancelar">Close</button></div>`, 'atajos');
}

// ---------- Barra de herramientas ----------
const HB = [['Split by Playhead', 'tijeras', () => dividirEn(E.pos)], ['Join Regions', 'unir', unirSel], ['Repeat Once', 'duplicar', repetirSel], ['Loop', 'ciclo', () => alternarBucle()], ['Mute', 'letraM', silenciarSel], ['Move to Playhead', 'catch', alCabezal], ['Nudge Left', 'retroceder', () => desplazar(-paso())], ['Nudge Right', 'avanzar', () => desplazar(paso())], ['Set Locators', 'autoh', cicloSel], ['Zoom', 'lupa', teclaZ], ['Colors', 'cuadros', () => menuColor($('#herram [data-h="10"]'))], ['Delete', 'borrador', borrarSel]];
AC.hb = el => HB[el.dataset.h][2]();

// ---------- Teclado ----------
function tecla(e) {
  if (e.key === 'Control' && !E.ctrl) { E.ctrl = true; cursores(); }
  if (teclaMenu(e)) return;
  const ed = e.target.matches?.('input,textarea,[contenteditable]'); if (ed) return;
  if (E.dia) { if (e.key === 'Escape') E.dia.cerrar(); if (e.key === 'Enter') { e.preventDefault(); $('.dia .prim')?.click(); } return; }
  const k = e.key.length === 1 ? e.key.toLowerCase() : e.key, c = e.ctrlKey || e.metaKey, a = e.altKey, s = e.shiftKey, enEd = E.foco === 'editor' && E.inferior === 'editor'; let f;
  const fila = d => () => { const v = visibles(), i = v.findIndex(p => E.selP.has(p.id)); const p = v[lim(i + d, 0, v.length - 1)]; selPista(p.id); $(`[data-fila="${p.id}"]`).scrollIntoView({ block: 'nearest' }); };
  const cod = e.code;
  if (c && a) f = { KeyN: dialogoPista, KeyA: () => nuevaPista('audio'), KeyS: () => nuevaPista('midi'), KeyD: s && (() => duplicarPista(true)) }[cod];
  else if (c) f = { z: s ? rehacer : deshacer, y: rehacer, a: selTodo, c: copiar, x: () => E.selR.size && cortar(), v: pegar, 2: () => E.inferior === 'mezclador' || inferior('mezclador'), r: repetirSel, j: unirSel, d: s ? crearPila : () => duplicarPista(false), u: s && deshacerPila, b: dialogoBounce, s: () => noEsta('Save'), o: () => noEsta('Open…'), Backspace: borrarPistas, Delete: borrarPistas }[k];
  else if (a) f = { KeyT: () => dividirEn(E.pos), KeyN: s && (() => E.selR.size && nombrarPorPista()), KeyH: () => AC.menuCab($('[data-ac="menuCab"]')), Quote: AC.masMar, Minus: AC.masMar, ArrowLeft: () => desplazar(-paso()), ArrowRight: () => desplazar(paso()), ArrowUp: enEd && (() => transponer(s ? 12 : 1)), ArrowDown: enEd && (() => transponer(s ? -12 : -1)) }[cod];
  else if (s) f = { k: () => AC.cuenta($('[data-ac="cuenta"]')), l: alternarBucle, n: () => { const [i] = E.selR; i && renReg(i); }, Enter: renPista }[k];
  else f = {
    ' ': tocar, Enter: () => { irA(0); mostrar(0); }, r: grabar, c: AC.t_ciclo, k: () => AC.metro($('[data-ac="metro"]')), ',': AC.t_atras, '.': AC.t_adel, u: cicloSel, l: alternarBucle, x: () => inferior('mezclador'), e: () => inferior('editor'), p: () => inferior('editor'), y: () => inferior('smart'), b: () => panel('explorador'), i: () => panel('inspector'), d: () => derecha('listas'), o: () => derecha('archivos'), a: alternarAuto, g: alternarGlobales, v: alternarPlugins, z: teclaZ, m: silenciarSel, s: () => { const ps = [...E.selP].map(buscaP).filter(Boolean), v = !ps[0].s; ps.forEach(p => p.s = v); refrescarEstados(); },
    q: () => enEd ? AC.aplicarQ() : (() => { const rs = regsSel().filter(([r]) => r.notas); if (!rs.length) return aviso('Select a MIDI region'); guardar(); rs.forEach(([r, p]) => { cuantizar(r.notas, '1/16 Note'); r.q = '1/16 Note'; refrescarReg(r, p); }); renderInspector(); })(), t: () => abrirMenu(menuHerr('her1'), { x: raton.x + 4, y: raton.y + 4, clase: 'herr' }), ';': alCabezal, 'ñ': alCabezal, Delete: enEd ? borrarNotas : borrarSel, Backspace: enEd ? borrarNotas : borrarSel, ArrowUp: enEd ? () => transponer(1) : fila(-1), ArrowDown: enEd ? () => transponer(-1) : fila(1), F1: dialogoAtajos,
    Escape: () => { const w = $$('.plug.activa').at(-1); if (E.marq) { E.marq = null; pintarMarquee(); } else if (w && w.dataset.plug) AC.plugCerrar($('.luz', w)); else { E.her1 = 'puntero'; barraPistas(); selReg([]); } },
  }[k];
  if (typeof f === 'function') { e.preventDefault(); if (!e.repeat || /Arrow|^[,.]$/.test(k) || (c && k === 'z')) f(); } else if (e.key === 'Alt') e.preventDefault();
}
addEventListener('keydown', tecla);
addEventListener('keyup', e => { if (e.key === 'Control') { E.ctrl = false; cursores(); } }); addEventListener('blur', () => { E.ctrl = false; cursores(); });

// ---------- Delegación de eventos ----------
// Los botones que abren un menú responden al pulsar, no al soltar: se puede arrastrar hasta la opción
const AL_PULSAR = new Set(['fxNuevo', 'inst', 'envNuevo', 'envio', 'entrada', 'salida', 'grupo', 'modoAuto', 'modoAutoC', 'ajuste', 'cuant', 'colorP', 'menuMez', 'pq', 'herPiano', 'menuPiano', 'plugPre', 'lcdMenu', 'her1', 'her2', 'ajuste2', 'arrastre', 'menuP', 'menuCab']);
addEventListener('pointerdown', e => {
  const pl = e.target.closest('.plug'); if (pl && pl.dataset.plug) activarPlug(pl);
  if (e.target.closest('#inferior') && E.inferior) { E.foco = E.inferior === 'editor' ? 'editor' : 'mezcla'; pintarFoco(); }
  if (e.target.closest('.menu,.velo') && !e.target.closest('[data-pd]')) return;
  const b = e.target.closest('[data-ac]'); if (b && !e.button && AL_PULSAR.has(b.dataset.ac)) { e.preventDefault(); return AC[b.dataset.ac](b, e); }
  if (b && !b.matches('.reg')) return;
  if (document.activeElement?.matches('input.ren')) document.activeElement.blur();
  const d = e.target.closest('[data-pd]'); if (d) return PD[d.dataset.pd]?.(d, e);
  if (e.target.closest('.carril')) pulsarCarril(e); else if (e.target.id === 'vacio' && !e.button) { selReg([]); }
});
addEventListener('click', e => {
  const b = e.target.closest('[data-ac]'); if (b && !AL_PULSAR.has(b.dataset.ac)) { if (b.dataset.ac === 'fx' && e.altKey) { const [f] = buscaFx(b.dataset.fx); f.on = !f.on; reCanales(); return; } AC[b.dataset.ac]?.(b, e); }
  const p = e.target.closest('[data-panel],[data-inf],[data-der]'); if (p) { const d = p.dataset; d.panel ? panel(d.panel) : d.inf ? inferior(d.inf) : derecha(d.der); }
  if (e.target.closest('button') && !E.dia) document.activeElement?.blur?.();
});
addEventListener('dblclick', e => {
  if (e.target.closest('.menu,button')) return; const pt = e.target.closest('.ap'); if (pt) { const p = buscaP(pt.closest('.fila').dataset.fila); guardar(); p.auto.splice(+pt.dataset.ap, 1); pt.closest('.auto').innerHTML = autoHTML(p); return; }
  const d = e.target.closest('[data-dc]'); if (d) return DC[d.dataset.dc]?.(d, e); const r = e.target.closest('#filas .reg[data-reg]'); if (r && herrActiva(e) === 'puntero' && !E.auto) return abrirEn(r.dataset.reg); if (e.target.id === 'vacio') dialogoPista();
});
addEventListener('contextmenu', e => {
  if (e.target.closest('[contenteditable],input')) return; e.preventDefault(); if (E.dia || e.target.closest('.menu') || (e.ctrlKey && e.button === 0)) return;
  const c = e.target.closest('[data-cx]'); if (c) return CX[c.dataset.cx](c, e); const r = e.target.closest('#filas .reg[data-reg]'); if (r) return menuPasaje(e, r.dataset.reg);
  if (e.target.closest('.carril')) abrirMenu(itEd(), { x: e.clientX, y: e.clientY, e }); else if (e.target.id === 'vacio') abrirMenu([{ t: 'Crear pista…', ok: dialogoPista }], { x: e.clientX, y: e.clientY, e });
});
// Forma del cursor según la zona del pasaje
$('#lienzo').addEventListener('pointermove', e => { const el = e.target.closest('.reg[data-reg]'); if (!el || document.body.classList.contains('arrastrando')) return; const c = herrActiva(e) === 'puntero' ? { izq: 'ew-resize', der: 'ew-resize', bucle: 'e-resize', cuerpo: '' }[zona(el, e)] : ''; if (el.style.cursor !== c) el.style.cursor = c; el.classList.toggle('zbucle', c === 'e-resize'); });
$('#lienzo').addEventListener('wheel', e => {
  if (!e.altKey && !e.ctrlKey) return; e.preventDefault(); const d = e.deltaY || e.deltaX;
  if (e.altKey && !e.shiftKey && !e.ctrlKey) ponerAlto(E.fh * Math.exp(-d * .0016)); else { const r = $('#lienzo').getBoundingClientRect(); zoomA(E.zObj * Math.exp(-d * .0022), Math.max(0, (e.clientX - r.left) / Z - E.hw)); }
}, { passive: false });
addEventListener('wheel', e => { if (e.ctrlKey) e.preventDefault(); }, { passive: false });
$('#asaCab').addEventListener('pointerdown', e => { const w = E.hw; arrastrar(e, { cursor: 'ew-resize', mover: dx => { E.hw = lim(w + dx, 300, 620); $('#app').style.setProperty('--hw', E.hw + 'px'); $('#pistas').dataset.modo = modoFila(); }, soltar: () => { pintarMarquee(); dibujarTodo(); } }); });
$('#asaInf').addEventListener('pointerdown', e => { const i = $('#inferior'), h = i.offsetHeight; i.style.transition = 'none'; arrastrar(e, { cursor: 'ns-resize', mover: (x, dy) => (E.hiMano = true, $('#app').style.setProperty('--hi', lim(h - dy, 180, innerHeight / Z - 330) + 'px')), soltar: () => { i.style.transition = ''; if (E.inferior === 'editor') renderEditor(); } }); });
let exT; $('#exBus').addEventListener('input', e => { EX.q = e.target.value; clearTimeout(exT); exT = setTimeout(listaExplorador, 60); }); $('#exBus').addEventListener('keydown', e => { if (e.key === 'Escape') { e.target.value = EX.q = ''; listaExplorador(); e.target.blur(); } });

// ---------- Arranque ----------
function renderTodo() { renderPistas(); renderInspector(); pintarMarcadores(); if (E.inferior === 'mezclador') renderMezclador(); if (E.inferior === 'editor') renderEditor(); if (E.inferior === 'smart') renderSmart(); if (E.derecha) renderDerecha(); }
function escala() { // por debajo de 1840 px de ancho la ventana entera se reduce, para conservar las proporciones
  Z = Math.min(1, innerWidth / 1840); const a = $('#app'); a.style.zoom = Z; a.style.width = innerWidth / Z + 'px'; a.style.height = innerHeight / Z + 'px'; if (!E.hiMano) a.style.setProperty('--hi', Math.min(470, innerHeight / Z * .47) + 'px'); cerrarMenus(true); vaciarVidrio();
}
$('#barraTop').innerHTML = `<span class="luces"><i class="luz roja"></i><i class="luz amarilla"></i><i class="luz verde"></i></span>${ico('logo', 'lg')}<b class="marca">OpenLogic</b>${Object.keys(MENUS).map(m => `<span class="mtop" data-pd="menuTop" data-menu="${m}">${m}</span>`).join('')}<span class="hueco"></span><span class="tit">${ico('documento')}Untitled 1 - Tracks</span>`;
$('#herram').innerHTML = `<div>${HB.map(([t, i], k) => `<button data-ac="hb" data-h="${k}">${ico(i)}<span>${t}</span></button>`).join('')}</div>`;
escala(); $('#app').style.setProperty('--hw', E.hw + 'px'); $('#pistas').style.setProperty('--fh', E.fh + 'px'); $('#contenido').style.setProperty('--total', E.total); ponerZ();
barraControl(); renderLcd(); barraPistas(); renderArriba(); renderPistas(); renderInspector(); renderExplorador(); pintarFoco();
let reT; addEventListener('resize', () => { escala(); clearTimeout(reT); reT = setTimeout(() => { dibujarTodo(); if (E.inferior === 'editor') renderEditor(); }, 120); });
$('#lienzo').scrollLeft = 12 * E.z; requestAnimationFrame(tick);
requestAnimationFrame(() => document.body.classList.add('lista'));
