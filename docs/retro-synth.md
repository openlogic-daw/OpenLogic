# Retro Synth

Cuatro motores (Analog, Sync, Table, FM) con el mismo filtro, envolventes y efectos. VST3, en `plugins/retro-synth` (30-12-2026). Estudiado en Logic Pro 13 con 43 exportaciones; capturas en `referencias/logic13-mac/retro-synth/`.

**Estado:** instalado y probado dentro de OpenLogic: se carga, suena, cambia de motor, y el sonido de fábrica exportado se comparó con Logic. **Falta oírlo.** Mover perillas y guardar solo se probó con el probador.

## Table no trae las tablas de Logic
Las de Logic son material de Apple y no se copian. Hay seis propias, hechas con armónicos en `engine.cc`: Digital Sweep, Organ Pipes, Hollow Reed, Vowels, Bright Bells y Pulse Comb. **Este motor no suena como el de Logic;** los controles son los mismos.

## Tampoco están
MIDI Mono Mode, Ctrl X (el controlador a elegir) y *Wave Variation*.

## El sonido, medido
- **Osciladores:** limpios, sin saturación ni paso alto, al contrario que ES M, P, E y ES1. La sierra cae. Mix funde en línea recta.
- **Sine Level:** al máximo, un seno el doble de alto que la sierra.
- **Sync:** el segundo va `16^Sync` veces más rápido.
- **FM:** el modulador es `s(p) + ¼ · s(2p + ⅛ de vuelta)`. **Shape** acorta la subida del seno, de media vuelta a 0,053. **Harmonic** elige el armónico 1 a 16 y funde los vecinos con `cos²(π(k − r)/3)`; **Inharmonic** los sube todos hasta 1. Índice, en radianes: `9π · FM² · e^(−f/1642)`.
- **Filtro:** los de Quick Sampler, con centro en la tecla 60 y Key al 1 = una octava por octava. En los Lush, k = 5,98 · Resonance y lo que vuelve satura en 0,741 con `q − 4q³/27`.
- **LFO y Vibrato:** empiezan en 0 y subiendo **con cada nota**. Vibrato, en semitonos. LFO a Cutoff, ±1 de su recorrido; a Shape, ±0,5 del ciclo.
- **Filter FM:** un seno de la misma nota mueve Cutoff 0,35 de su recorrido; a la izquierda siempre y a la derecha con la envolvente.
- **Envolvente:** el ataque apunta a 1,5 y se corta en 1. Decay y Release quitan 20 dB en su tiempo.
- **Fuerza:** en línea recta.
- **Glide:** en semitonos, nueve décimas en su tiempo.
- **Stereo Spread:** potencia constante. **Sin unísono, cada nota cae en un punto al azar;** con él, las voces van a distancias iguales, con `√(2/voces)` de nivel.
- **Chorus:** mitad directa y mitad copia al máximo, 0,4–9,4 ms. **Flanger:** 0,6–5,4 ms, con la mitad de vuelta. Triángulo, e izquierda y derecha opuestas.

## Comparado con Logic
Onda contra onda (−30 dB es un 3 % de la señal, −60 un 0,1 %):

| Ajuste | Resto, dB |
|---|---|
| Sierra, cuadrada, triángulo y seno | −32 a −49 |
| Pulso al 0 % | −21 a −25 |
| Sync | −24 a −36 |
| FM: modulador solo, afinado | −23 a −74 |
| FM: portadora, Shape 0 | −24 a −42 |
| FM: portadora con Shape a la mitad | −10 a −12 |
| FM: Harmonic o Shape al máximo con portadora | no casa la onda; por octavas, casi siempre a menos de 6 dB, y más en las notas agudas |
| Filtro LP 24dB Lush | −38 a −44 |
| Resonance a la mitad y al máximo | −27 a −40 y −14 a −34 |
| Filter FM | −23 a −34 |
| Vibrato, glide y ancho de pulso | a milésimas |
| Niveles de Chorus y Flanger | iguales |
| **De fábrica, desde OpenLogic** | −24 a −27; volumen a 0,3 dB |

## Supuesto, por medir
Los otros 17 filtros aquí (se midieron en Quick Sampler) · Autobend, que baja desde 12 semitonos, y los modos de Glide menos *All Osc* · cuánto desafina Voice Detune (±11 centésimas al máximo) · unísono de 8 · Formant · el alcance de rueda, presión y fuerza · las notas de *Sync*, sin confirmar la lista · los recorridos de Vibrato Depth, Rate, Semitones y Glide · Drive no existe aparte: *Filter FM/Drive* solo se midió con Lush.

## Procesador
16 notas a la vez con unísono de 2: un 20 % de un núcleo en Analog y un 40 % en FM. Hay 64 voces en total, así que con unísono de 8 suenan 8 notas.

## La ventana
1024 × 664 al 100 %, con tres pieles: Analog y Sync, Table y FM. Settings y la pestaña Vibrato son páginas (dos controles que solo usa la ventana). Los menús se cambian con un clic en cada mitad o con la rueda: **la base no tiene menús desplegables todavía.** En las pantallas, cada cuarto se arrastra.
