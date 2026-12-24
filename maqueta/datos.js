// Proyecto de ejemplo y listas fijas. El tiempo se mide en negras (4 por compás).
const COLORES = {
  // c: cuerpo · cl: título seleccionado · ci: icono · cn: contenido
  cian:    { c: '#167c97', cl: '#b7f2fe', ci: '#2fb5e3', cn: '#b4ecfa' },
  ambar:   { c: '#c09a0d', cl: '#ffe98a', ci: '#f2b91d', cn: '#fff0b0' },
  morado:  { c: '#332551', cl: '#d9c8ff', ci: '#6a3bc4', cn: '#a68be0' },
  azul:    { c: '#3063a1', cl: '#c3deff', ci: '#4c9bff', cn: '#c6deff' },
  violeta: { c: '#6638a7', cl: '#e2ccff', ci: '#8f5cf0', cn: '#dcc6ff' },
  naranja: { c: '#9d4c18', cl: '#ffd5b8', ci: '#ff8a3c', cn: '#ffd0ac' },
  magenta: { c: '#a01aa0', cl: '#ffc8fb', ci: '#ea4fe0', cn: '#ffc4fa' },
  rojo:    { c: '#c43c11', cl: '#ffd0bf', ci: '#ff6a3d', cn: '#ffcdb8' },
  verde:   { c: '#2f8f4a', cl: '#b9fecc', ci: '#46d46b', cn: '#c3f7d0' },
};

const NOMBRE_COLOR = { cian: 'Cyan', ambar: 'Amber', morado: 'Purple', azul: 'Blue', violeta: 'Violet', naranja: 'Orange', magenta: 'Magenta', rojo: 'Red', verde: 'Green' };

let _uid = 0;
const uid = () => 'x' + (++_uid);

// Acordes de la pieza: dos compases cada uno
const PROGRESION = [['Em', [52, 59, 64, 67, 71]], ['C', [48, 60, 64, 67, 72]], ['G', [55, 59, 62, 67, 71]], ['D', [50, 57, 62, 66, 69]]];
const nota = (b, d, n, v = 92) => ({ id: uid(), b, d, n, v });

function notasPiano(variante = 0) {
  const s = [];
  PROGRESION.forEach(([, ns], i) => {
    const b = i * 4;
    s.push(nota(b, 3.5, ns[0], 96));
    ns.slice(1).forEach((n, k) => s.push(nota(b + (variante ? k * .5 : 0), variante ? 3.5 - k * .5 : 1.5, n, 72 + k * 9)));
    if (!variante) ns.slice(2).forEach((n, k) => s.push(nota(b + 2.5, 1, n, 58 + k * 12)));
    s.push(nota(b + 3.5, .5, ns[3] + 2, 40 + i * 20));
  });
  return s;
}
function notasArpegio() {
  const s = [];
  for (let i = 0; i < 32; i++) { const ns = PROGRESION[Math.floor(i / 8) % 4][1]; s.push(nota(i * .5, .42, ns[1 + (i * 3) % 4] + (i % 8 === 7 ? 12 : 0), 45 + (i * 37) % 75)); }
  return s;
}
const notasColchon = () => PROGRESION.flatMap(([, ns], i) => ns.slice(1, 4).map(n => nota(i * 4, 4, n + 12, 64)));

const patronEjemplo = () => ({
  filas: [
    ['Kick', 'bombo', '#d63fd0', [110, 0, 0, 0, 0, 0, 0, 70, 110, 0, 90, 0, 0, 0, 0, 0]],
    ['Snare', 'caja', '#ef8a35', [0, 0, 0, 0, 112, 0, 0, 0, 0, 0, 0, 0, 112, 0, 0, 45]],
    ['Hi-Hat', 'charles', '#2fbfc7', [90, 50, 80, 50, 90, 50, 80, 50, 90, 50, 80, 50, 90, 50, 80, 60]],
    ['Tom', 'tom', '#4bc46a', [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 80, 95, 0]],
    ['Shaker', 'percusion', '#7a5cf0', [0, 0, 70, 0, 0, 0, 70, 0, 0, 0, 70, 0, 0, 0, 70, 0]],
    ['Crash', 'platillo', '#2fbfc7', [100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]],
  ].map(([n, ic, col, pasos]) => ({ n, ic, col, pasos })),
});

const reg = (ini, dur, nombre, tipo, x = {}) => ({ id: uid(), ini, dur, nombre, tipo, off: 0, bucle: 0, gan: 0, fi: 0, fo: 0, max: dur, ...x });
const aud = (ini, dur, nombre, onda, x = {}) => reg(ini, dur, nombre, 'audio', { onda, sem: _uid, ...x });
const mid = (ini, dur, nombre, notas, x = {}) => reg(ini, dur, nombre, 'midi', { notas, ...x });
const pat = (ini, dur, nombre, x = {}) => reg(ini, dur, nombre, 'patron', { pat: patronEjemplo(), ...x });

const pista = (nombre, icono, color, tipo, vol, regiones, x = {}) => ({
  id: uid(), nombre, icono, color, tipo, vol, pan: 0, m: false, s: false, r: false, i: false,
  fx: [], inst: null, envios: [], salida: 'Stereo Out', entrada: tipo === 'audio' ? 'Input 1' : null,
  auto: [], modo: 'Read', smart: [64, 80, 30, 100, 50, 20, 70, 45], regiones, ...x,
});

function proyectoEjemplo() {
  const fx = (...ns) => ns.map(n => ({ id: uid(), n, on: true }));
  const bat = pista('Drums', 'bateria', 'violeta', 'pila', -1.5, [], { abierta: true, salida: 'Stereo Out', fx: fx('Compressor', 'Channel EQ') });
  const h = (nombre, icono, vol, regs, x = {}) => pista(nombre, icono, 'cian', 'audio', vol, regs, { padre: bat.id, salida: 'Bus 3', ...x });
  return [
    pista('Grand Piano', 'piano', 'cian', 'midi', -4.2, [
      mid(0, 16, 'Grand Piano', notasPiano(1)), mid(16, 16, 'Grand Piano.1', notasPiano(0)), mid(32, 16, 'Chorus', notasPiano(0)), mid(48, 16, 'Grand Piano.2', notasPiano(1)),
    ], { inst: 'Studio Piano', fx: fx('Channel EQ'), envios: [{ bus: 'Bus 1', n: 70 }], pan: -12 }),
    pista('Electric Bass', 'bajo', 'ambar', 'audio', 0, [aud(16, 16, 'Electric Bass', 'bajo'), aud(32, 32, 'Electric Bass.1', 'bajo')], { fx: fx('Channel EQ', 'Compressor', 'Amp Designer') }),
    pista('Rhythm Guitar', 'audio', 'ambar', 'audio', -7.5, [aud(8, 8, 'Guitar Intro', 'guitarra', { fi: 4 }), aud(32, 16, 'Rhythm Guitar', 'guitarra'), aud(48, 16, 'Rhythm Guitar.1', 'guitarra', { fo: 3 })], { fx: fx('Amp Designer'), pan: 24 }),
    pista('Lead Vocal', 'voz', 'naranja', 'audio', -2.1, [aud(18, 14, 'Lead Vocal#03', 'voz', { mono: true }), aud(32, 15, 'Lead Vocal Chorus', 'voz', { mono: true })], {
      fx: fx('Channel EQ', 'Compressor', 'DeEsser 2'), envios: [{ bus: 'Bus 1', n: 84 }, { bus: 'Bus 2', n: 40 }],
      auto: [{ b: 0, v: .74, c: 0 }, { b: 18, v: .74, c: 0 }, { b: 30, v: .82, c: .4 }, { b: 32, v: .68, c: 0 }, { b: 46, v: .8, c: -.4 }, { b: 48, v: .3, c: 0 }],
    }),
    pista('Backing Vocals', 'voz', 'magenta', 'audio', -9, [aud(32, 16, 'Backing Vocals', 'voz', { mono: true })], { fx: fx('Chorus'), envios: [{ bus: 'Bus 1', n: 96 }], pan: -30 }),
    pista('Arpeggio', 'midi', 'morado', 'midi', -8.4, [mid(16, 16, 'Arpeggio', notasArpegio(), { bucle: 16 }), mid(48, 16, 'Arpeggio.1', notasArpegio())], { inst: 'Alchemy', fx: fx('Tape Delay'), pan: 18 }),
    pista('Pad', 'sinte', 'morado', 'midi', -12, [mid(0, 16, 'Pad', notasColchon()), mid(32, 16, 'Pad.1', notasColchon(), { bucle: 16 })], { inst: 'Alchemy', fx: fx('ChromaVerb') }),
    pista('Sequence', 'midi', 'azul', 'midi', -6.3, [pat(16, 4, 'Pattern 1', { bucle: 12 }), pat(32, 4, 'Pattern 2', { bucle: 28 })], { inst: 'Drum Machine Designer' }),
    bat,
    h('Drums (Kick)', 'bombo', 0, [aud(32, 16, 'Drums (Kick)', 'bombo'), aud(48, 16, 'Drums (Kick).1', 'bombo')], { fx: fx('Noise Gate', 'Channel EQ') }),
    h('Drums (Snare)', 'caja', -1.8, [aud(32, 16, 'Drums (Snare)', 'caja'), aud(48, 16, 'Drums (Snare).1', 'caja')], { fx: fx('Channel EQ'), envios: [{ bus: 'Bus 2', n: 60 }] }),
    h('Drums (Hi-Hat)', 'charles', -6, [aud(32, 16, 'Drums (Hi-Hat)', 'charles'), aud(48, 16, 'Drums (Hi-Hat).1', 'charles')], { pan: 20 }),
    h('Drums (Toms)', 'tom', -3.4, [aud(32, 16, 'Drums (Toms)', 'tom')]),
    h('Drums (Cymbals)', 'platillo', -8, [aud(32, 16, 'Drums (Cymbals)', 'plato'), aud(48, 16, 'Drums (Cymbals).1', 'plato')]),
    h('Drums (Percussion)', 'percusion', -10, [aud(40, 24, 'Drums (Percussion)', 'perc')], { pan: -34 }),
  ];
}

const BUSES = () => [
  pista('Reverb', 'audio', 'verde', 'bus', -6, [], { fx: [{ id: uid(), n: 'ChromaVerb', on: true }], entrada: 'Bus 1' }),
  pista('Delay', 'audio', 'verde', 'bus', -9, [], { fx: [{ id: uid(), n: 'Tape Delay', on: true }], entrada: 'Bus 2' }),
];

const GLOBALES = {
  arreglo: [[0, 16, 'Intro', '#4c5f8f'], [16, 16, 'Verse', '#3b7a5c'], [32, 16, 'Chorus', '#8d4f86'], [48, 16, 'Outro', '#8a6a34']],
  marcadores: [[0, 'Start'], [18, 'Vocals In'], [32, 'Chorus']],
};

const CATEGORIAS_FX = {
  'Dynamics': ['Compressor', 'Limiter', 'Noise Gate', 'DeEsser 2', 'Expander'],
  'EQ': ['Channel EQ', 'Single Band EQ', 'AutoFilter'],
  'Reverb': ['ChromaVerb', 'Space Designer'],
  'Delay': ['Tape Delay', 'Echo', 'Stereo Delay'],
  'Modulation': ['Chorus', 'Flanger', 'Phaser', 'Tremolo'],
  'Distortion': ['Amp Designer', 'Overdrive', 'Bitcrusher'],
  'Metering': ['MultiMeter', 'Loudness Meter', 'Tuner'],
};
const CATEGORIAS_INST = {
  'Vintage Keys': ['Studio Piano', 'Vintage Electric Piano', 'Vintage B3'],
  'Synthesizer': ['Alchemy', 'EFM1', 'Retro Synth'],
  'Drums': ['Drum Machine Designer', 'Drum Kit Designer'],
  'Sampler': ['Quick Sampler'],
};
const VST_EJEMPLO = { 'VST3': ['Synth A (VST3)', 'Compressor B (VST3)', 'Reverb C (VST3)'], 'VST2': ['Filter D (VST2)', 'Tape E (VST2)'] };

const NOTAS_PROYECTO = `<b>Mix ideas</b><br>– Raise the vocal in the chorus (automation is in place: press A)<br>– Try the drums without toms<br>– The arpeggio comes in at bar 5`;
