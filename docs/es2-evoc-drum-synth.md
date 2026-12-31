# ES2, EVOC 20 PolySynth y Drum Synth

En VST3, en `plugins/es2`, `plugins/evoc-ps` y `plugins/drum-synth` (30-12-2026). Capturas de ES2 y EVOC en `referencias/logic13-mac/plugins/`; de Drum Synth, en `drum-synth/`.

**Estado:** instalados y probados dentro de OpenLogic 0.6.0: se cargan, suenan y se exportan. **Falta oírlos.** De cada uno se exportó **solo el sonido de fábrica** de Logic: lo demás está hecho según la captura, el manual y lo medido en los otros sintetizadores. La cifra es la diferencia mediana de nivel por bandas; ver `teclados-clasicos.md`.

## ES2 — 2,5 dB de fábrica
Tres osciladores (con pulso, FM, sincronía, anillo y ruido), mezcla en triángulo, dos filtros en paralelo o en serie, tres envolventes, dos LFO, matriz de diez filas con *via* e inversión, distorsión, Chorus, Flanger y Phaser, y las diez macros.
- **Las 24 Digiwaves son nuestras;** las cien de Logic son de Apple.
- **No están:** la envolvente Vector, RND, la asignación MIDI de las macros, *side chain* ni los destinos y fuentes menos usados.
- **Supuesto:** el alcance de cada destino de la matriz (Pitch, 36 semitonos por el cuadrado; Cutoff, todo el recorrido), las curvas de los filtros con resonancia y los tiempos.

## EVOC 20 PolySynth — 3,4 dB de fábrica
Sinte de FM o de dos ondas, ruido, filtro, y vocoder de 5 a 20 bandas con Formant Stretch y Shift, detección de consonantes, dos LFO y Ensemble.
- **Entrada lateral:** es el primer instrumento con ella (`About::listens` en la base). El probador comprueba que el vocoder sigue a lo que entra. **Falta probarla dentro de OpenLogic** eligiendo una pista en Side Chain.
- Para usarlo de vocoder: Signal en *Voc* y una pista en Side Chain. De fábrica viene en *Syn*, como en Logic.
- Las ondas digitales son nuestras. **Supuesto:** todo menos el sonido de fábrica.

## Drum Synth
24 percusiones en cuatro familias, cada una con sus controles.

| Medidos | Diferencia |
|---|---|
| Snappy Snare | 1,7 dB |
| Heavy Kick | 2,1 dB; el volumen casa a 1 dB |
| Deep Tom, Crash Cymbal | 4,3 y 4,5 dB |

- **Las otras 20 no se midieron:** el nombre es el de Logic, el sonido es a criterio.
- Se supone que todos los tipos de una familia tienen los mismos controles; en Logic solo se vio el primero de cada una. De los modos solo se vio *Mono*.
