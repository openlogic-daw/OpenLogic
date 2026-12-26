# Efectos MIDI

Ranura encima del instrumento (fila «Efectos MIDI» del mezclador). Al llenar una ranura aparece otra vacía. Se pintan en verde.
Menú: Sin módulo · Arpeggiator · Chord Trigger · Modifier · Modulator · Note Repeater · Randomizer · Scripter · Transposer · Velocity Processor · Grabar MIDI en la pista de aquí

### Arpeggiator
- Play ✓ · dos iconos para arrastrar un patrón MIDI (hacia dentro / hacia fuera) · Latch · Delete Last · Clear
- Mode (Latch): Reset · Transpose ✓ · Gated Transpose · Add · Add Temporarily · Through
- Note Order: Rate 1/16 (sync) · arriba ✓ · abajo · arriba/abajo · fuera/dentro · aleatorio · como se toca (mano) · Variation 1…4 · Oct Range 1…4
- **Pattern**: Live ✓ / Grid. Grid: 16 pasos con altura = velocidad, botón de acorde por paso, longitud arrastrable, patrón Custom con ‹ ›
- **Options**: Note Length 90 % + Random 0 % · Velocity 100 % (80 … As Played) + Random 0 % · Swing 50 % · Cycle Length As Played (Grid … As Played)
- **Keyboard**: Input Snap Link to Rate · Key C (atenuado) · Scale Chromatic · Keyboard Split (encendido)
- **Controller**: 4 asignaciones controlador → destino; la primera 64 Sustain → Latch, el resto Off → None
### Chord Trigger
Single ✓ / Multi · Learn · Clear · teclado de entrada con rango Trigger Keys · teclado de salida · Chord Transpose 0 · panel ›.
### Modifier
Thru ✓ · Input Event Velocity · Re-Assign To 1 Mod Wheel · Scale 200 % · Add 0.
### Modulator
- LFO ✓: 4 ondas (triángulo ✓, seno, cuadrada, aleatoria) · Symmetry 0 · Trigger Free ✓ / Multi / Single · Steps per LFO Cycle ∞ · Rate 1/4 sync · To 1 Mod Wheel · Output Level · Offset
- ENV (apagada): Delay 0 · Attack 1000 · Hold 1000 · Release 1000 ms · Trigger LFO / Multi ✓ / Single · ENV to LFO Rate · ENV to LFO Amp · Steps per ENV Pass 100 · To Off · Output Level · Offset
- Dos osciloscopios animados con la salida
### Note Repeater
Thru ✓ · Delay 1/8 sync · Repeats 3 · Transpose 0 · Velocity Ramp 100 % · gráfica de repeticiones · panel ›.
### Randomizer
Event Type Velocity · Input Range 0–127 · Random 127 · Weight 0 % (Low…High) · Output Offset 0 · panel ›.
### Scripter
Ventana de parámetros con «Open Script in Editor» y un Script Editor aparte: Run Script, editor JavaScript con números de línea y colores, consola. Script inicial: `HandleMIDI(event)` con `event.trace()` y `event.send()`.
### Transposer
Transpose 0 semi · Root C · Scale Chromatic · teclado de una octava · panel ›.
### Velocity Processor
Process Note ON ✓ / Note OFF · Mode Compress or Expand (menú) · curva entrada/salida 1–127 · Threshold 62 · Ratio 1.750 · Make Up 1. (Otros modos y la parte inferior: no verificados.)

## Todos los parámetros
Leídos en `Visualización → Controles` de cada ventana. Si algo no coincide con lo de arriba, vale esta lista.

### Menús comunes
- **Valores de nota:** 32 Bars · 16 Bars · 8 Bars · 4 Bars · 2 Bars · 1/1 Dotted · 1/1 · 1/2 Dotted · 1/1 Triplet · 1/2 · … · 1/64 Triplet · 1/128. Cada efecto usa un tramo: Arpeggiator 1/1 a 1/128, Modulator todos, Note Repeater 2 Bars a 1/64 Triplet.
- **Escalas:** Chromatic · Major · Major Pentatonic · Major Blues · Lydian · Mixolydian · Phrygian Dominant · Minor Pentatonic · Minor Blues · Japanese · Natural Minor · Harmonic Minor · Melodic Minor · Dorian · Phrygian · Locrian · South-East Asian.
- **Destino («To»):** Off · Learn Plug-in Parameter · Learn MIDI · Aftertouch · Pitchbend · controladores.

### Arpeggiator
- Play ✓ · Silent Capture · Latch · Latch Mode Transpose (Reset, Transpose, Gated Transpose, Add, Add Temporarily, Through)
- Rate 1/16 · Input Snap Link to Rate (None, Link to Rate) · Double Rate · Halve Rate
- Note Order Up (Up, Down, Up & Down, Outside-In, Random, As Played) · Variation 1–4 · Octave Range 1–4 · Octaving Mode Octaves (Octaves, Inversions) · Lock As Played Order
- Note Length 1–150 % (90) · Note Length Random 0–100 % · Swing 50–99 % · Cycle Length As Played (Grid, 1–32, As Played)
- Velocity Base 1–127 (80) · Velocity Range 0–100 % (100) · Velocity Alteration Random (Random, (De-)Crescendo) · Velocity Random 0–100 %
- Key C · Scale Chromatic · Keyboard Split apagado · Arpeggio Range 41–108 · Remote Range 36–40
- Cuatro MIDI Controller + destino (None, Note Length, Note Length Random, Velocity Range, Velocity Base, Velocity Random, (De-)Crescendo, Latch, Silent Capture)
- Grid: Length 1–16; por paso, Velocity, Tie y Chord · Grid Capture · Add Tie, Rest y Chord Step · patrones guardados, Custom, Next y Previous Pattern

### Chord Trigger
Mode Single (Single, Multi) · Range Low 21 · Range High 108 · Trigger Key 57 · Learn · Clear · Clear All · Learn Remote Off · Chord Transpose ±48

### Modifier
Thru ✓ · Input Event Velocity (Note Number, Velocity, Release Velocity, Aftertouch, Pitchbend, Pitchbend Up, Pitchbend Down, Program Change, controladores) · Re-Assign To 1 Mod Wheel (los mismos y Tuning) · Scale ±200 % (200) · Add ±126 (0)

### Modulator
- **LFO:** On ✓ · Sync ✓ · Shape Triangle (Triangle, Sine, Pulse, Random) · Symmetry ±100 % · Rate 1/4, o desde 0.01 Hz sin sync · Steps per LFO Cycle 2–∞ (∞) · Trigger Free (Single, Multi, Free) · Trigger Phase · To 1 Mod Wheel · Output Level 0–100 % (100) · Output Offset ±100 %
- **ENV:** On apagado · Sync · Delay 0, Attack 1000, Hold 1000, Release 1000 ms (0–10000) · Trigger Multi (Single, Multi, LFO) · Steps per ENV Pass 2–100 (100) · ENV to LFO Rate ±100 % · ENV to LFO Amp ±100 % · To Off · Output Level 50 % · Output Offset ±100 %
- MIDI Channel Auto (Auto, 1–16)

### Note Repeater
Thru ✓ · Sync ✓ · Delay 1/8 · Repeats 0–99 (3) · Transpose ±24 · Velocity Ramp 1–200 % (100) · Note Range 0–127

### Randomizer
Event Type Velocity (Note Number, Velocity, Release Velocity, Aftertouch, Poly Aftertouch, Tuning, Pitchbend, controladores) · Input Range 0–127 · Random Amount 0–127 (127) · Weight ±100 % · Output Offset ±127 · Probability 0–100 % (100) · Seed Random (Random, 1–50)

### Transposer
Transpose ±24 · Root C · Scale Chromatic (las comunes y User) · doce notas · Retrigger Held Notes apagado · Processing Order Transpose > Scale (o Scale > Transpose)

### Velocity Processor
- Note On ✓ · Note Off · Note Range 0–127 · Mode
- **Compress or Expand:** Threshold 1–127 (62) · Ratio 0.125–8 (1.75) · Make Up ±126 (1) · Auto Gain
- **Value or Range:** Value o Range · Value 1–127 (32) · mínimo y máximo, sin leer
- **Add and Scale:** Scale 0–200 % (50) · Add ±126 (0)
