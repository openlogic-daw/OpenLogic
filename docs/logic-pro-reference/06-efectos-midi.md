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
