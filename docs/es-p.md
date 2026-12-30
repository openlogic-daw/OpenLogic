# ES P

Sintetizador polifónico de ocho voces, VST3, en `plugins/es-p` (30-12-2026). Estudiado en Logic Pro 13; capturas en `referencias/logic13-mac/es-p/`.

**Estado:** compila solo, pasa el probador y el escáner VST3 de OpenLogic lo reconoce. Instalado. **Sin abrir dentro de OpenLogic y sin oírlo.**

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
- **Osciladores:** 4' suena una octava sobre la tecla. El triángulo tiene el primer armónico algo más fuerte.
- **Filtro:** el ladder de 24 dB de `logic-dsp` (Lush), con el mismo Cutoff que Quick Sampler. Full lo mueve una octava por octava, con centro en E3.
- **Resonancia al máximo:** oscila sola, pero floja: lo que vuelve al filtro se satura en 0,5 (`Filter::set_loop`). **Conviene probar lo mismo en Quick Sampler,** que al extremo suena fuerte de más.
- **Envolvente:** ataque en línea recta. Decay y Release recorren nueve décimas del camino en su tiempo (20 dB).
- **Fuerza:** proporcional en el filtro, al cuadrado en el volumen.
- **Vibrato:** mueve la frecuencia ±70 %, y no las notas por igual.
- **Overdrive:** después de sumar las voces, `sin(π/2 · g · x)`, con g = 9,04 al 100 % y 2,8 al 50 %.
- **Chorus:** mitad directa y mitad retardada al 100 %, con izquierda y derecha distintas.

### Comparado con Logic
Dieciocho ajustes, con las mismas notas:

| Parte | Diferencia |
|---|---|
| Triángulo, sierra y cuadradas | casi siempre 0–0,6 dB; hasta 1,4 en un grave |
| Ruido y filtro | 0–2 dB (el ruido no se repite igual) |
| Resonancia al 50 y 100 % | 0–2 dB |
| Envolvente de volumen | 0–0,5 dB; hasta 1,9 al empezar el ataque |
| Overdrive al 100 % | 0–2,5 dB |
| Overdrive al 50 % | el tercer armónico queda 6–9 dB bajo; el resto, 0–2,4 |
| Sonido de fábrica | 0–2,5 dB en los armónicos que se oyen |

## Supuesto, por medir
Recorrido exacto del wah (probado a ±50 % de Cutoff; parecido) · velocidad y retardo del Chorus · Octave en 8' y 16' · Gate · número de voces (ocho, por la documentación conocida, sin contarlas).

## La ventana
Panel generado por código. Los dos botones pequeños ponen Vib/Wah y ADSR Int en el centro. Pulsar otra vez 1/3, 2/3 o 3/3 apaga el seguimiento; en Logic no se ha comprobado si también.
