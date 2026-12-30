# ES P

Sintetizador polifónico de ocho voces, VST3, en `plugins/es-p` (30-12-2026). Estudiado en Logic Pro 13; capturas en `referencias/logic13-mac/es-p/`.

**Estado:** compila solo, pasa el probador y el escáner VST3 de OpenLogic lo reconoce. Instalado. **Abierto y exportado dentro de OpenLogic el 30-12-2026;** falta oírlo.

## Controles
Nombres y valores de *View ▸ Controls*:

| Control | De fábrica | Recorrido |
|---|---|---|
| Octave | 4' | 4', 8', 16' |
| Triangle, Sawtooth, Square | 0, 0, 28 % | |
| -1 Octave, -2 Octaves | 32, 100 % | cuadradas |
| Noise | 0 % | |
| Cutoff, Resonance | 22, 33 % | |
| Keytrack | Full | Off, 1/3, 2/3, Full |
| Filter Env Depth | 76 % | ±100 |
| Filter Vel, Volume Vel | 100, 0 % | |
| VCA Mode | ADSR | Gate, ADSR. No está en el panel |
| Attack, Decay, Sustain, Release | 0 ms, 568 ms, 0 %, 40,3 ms | 0–10000 ms |
| Overdrive, Chorus | 36, 0 % | |
| Volume | 0 dB | mínimo supuesto, −60 |
| LFO Speed | 0,02 Hz | 0,02–20 |
| Vibrato/Wah | 0 % | −100 vibrato, +100 wah |
| Bend Up, Bend Down, Tune | 12, Linked, 0 ct | supuesto como en ES M |

## El sonido, medido
- **Osciladores:** 4' suena una octava sobre la tecla. El triángulo tiene el primer armónico algo más fuerte. Las cuadradas caen a la vez que la sierra, y el triángulo está en lo más alto en ese salto: con otra fase la suma suena distinta aunque cada onda sea igual.
- **La mezcla satura antes del filtro:** `q − 4q³/27`, con q = x / 0,368. ES M hace lo mismo.
- **Filtro:** el ladder de 24 dB de `logic-dsp` (Lush), con el mismo Cutoff que Quick Sampler. Full lo mueve una octava por octava, con centro en E3.
- **Resonancia al máximo:** oscila sola, pero floja: lo que vuelve al filtro se satura (`Filter::set_loop`), en 0,96 hasta la mitad del mando y en 0,5 al final. **Conviene probar lo mismo en Quick Sampler,** que al extremo suena fuerte de más.
- **Envolvente:** el ataque apunta al doble y se corta al llegar. Sustain es proporcional. Decay y Release recorren nueve décimas del camino en su tiempo (20 dB).
- **Fuerza:** proporcional en el filtro, al cuadrado en el volumen. Volume Vel cuenta como `1 − (1 − v)²`: medido al 21 % aquí y al 9 % en ES M.
- **Vibrato:** mueve la frecuencia ±80 % con un triángulo, y no las notas por igual. La cantidad va al cuadrado (medido en ES E y ES1; aquí solo al 100 %).
- **Overdrive:** después de sumar las voces, `sin(π/2 · g · x)`, con g = 9,04 al 100 % y 2,8 al 50 %.
- **Chorus:** mitad directa y mitad retardada al 100 %, con izquierda y derecha distintas.

### Comparado con Logic
Onda contra onda, con la fase incluida. −30 dB significa que lo que sobra o falta es un 3 % de la señal.

| Sonido | Resto | Volumen |
|---|---|---|
| "Classic Octave Bass", C1 a C4, exportado desde OpenLogic | −26 a −39 dB | ±0,3 dB |
| De fábrica | −21 a −34 dB | |
| Cada oscilador solo | −27 a −43 dB | ±0,3 dB |
| Overdrive al 50 y 100 % | −31 a −41 dB | ±0,2 dB |
| Resonancia al 100 %, con ruido | 0–3 dB por banda | |

En C4 (72 en MIDI), los veinte primeros armónicos quedan a menos de 1 dB, y los siete primeros a 0,4 o menos. Más arriba de unos 5 kHz, con el filtro ya cerrado, el nuestro deja pasar 1–3 dB más; ahí está 75 dB o más por debajo de la nota. **Comparar siempre la onda y no solo los armónicos:** así se vieron el triángulo invertido y la saturación de la mezcla.

## Supuesto, por medir
Recorrido exacto del wah (probado a ±50 % de Cutoff; parecido) · velocidad y retardo del Chorus · Octave en 8' y 16' · Gate · número de voces (ocho, por la documentación conocida, sin contarlas).

## La ventana
Panel generado por código. Los dos botones pequeños ponen Vib/Wah y ADSR Int en el centro. Pulsar otra vez 1/3, 2/3 o 3/3 apaga el seguimiento; en Logic no se ha comprobado si también.
