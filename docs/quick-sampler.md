# Quick Sampler

Estudiado en Logic Pro 13 el 30-12-2026, en el Mac emulado. Capturas en `referencias/logic13-mac/quick-sampler/`. Lo que dice *medido* sale de audio exportado de Logic; lo que dice *supuesto* no se ha comprobado.

## Estado
Escrito el motor (Classic y One Shot) y la ventana. Compilado con OpenLogic (LV2), **sin ver la ventana**. El motor sí se ha ejecutado aparte y se ha comparado con Logic.

| Dónde | Qué |
|---|---|
| `libs/plugins/logic-dsp/` | Filtros, envolventes y LFO, para todos los instrumentos |
| `libs/plugins/a-quicksampler.lv2/` | `params.h` (tabla de controles), `engine.*` (sonido) y el plug-in LV2 |
| `gtk2_ardour/logic_quick_sampler.cc` | La ventana |
| `gtk2_ardour/logic_sampler.cc` | `quick_sampler_load`: copia el audio en `samplers/` del proyecto |
| `herramientas/quick_sampler_ttl.py` | Escribe el `.ttl` desde `params.h`; pasarlo tras cambiar la tabla |
| `herramientas/pruebas/quick_sampler.cc` | Ejecuta el motor sin OpenLogic |

## La ventana
1026 × 668 bajo la cabecera, al 100 %.

- **Pestañas:** Classic, One Shot, Slice, Recorder. Al lado, el archivo; `Snap` (Off, Zero Crossing, Transient+Note, Beat); `Zoom` vertical y horizontal; engranaje.
- **Onda:** regla en segundos (en compases con Flex). Marcadores azules de principio y final, grises de fundido. Con bucle, zona y onda amarillas, con sus marcadores arriba y el del crossfade abajo a la derecha.
- **Barra:** Root Key y afinación · Playback Forward/Reverse · Loop (No Loop, Forward, Reverse, Alternate, Play to End on Release) · Flex · Follow Tempo · Speed. En Slice: Mode (Transient+Note, Beat Divisions, Equal Divisions, Manual), Sensitivity, Start Key, Chromatic/White/Black, Gate, Play to End. En Recorder: Input, Monitor, Record Start, Threshold, medidor.
- **Menú del archivo:** Show in Finder, Rename, Remove, Clear History, Load…, Export…. Al cargar se elige *Original* u *Optimized*.
- **Engranaje:** Auto-Loop, Auto-Loop within Loop Area, Retune · Initialize Synth Parameters, Reimport Original, Reimport Optimized, Re-Analyze Transients and Tempo, Derive Tempo from Loop Length · Crop Sample, Crop Loop · Optimize Loop Start, Optimize Loop Crossfade/End · Write Sample Loop to Audio File · Delete Slice Marker, Slice Marker ignores Sensitivity · Create Sampler Track, Create Drum Machine Designer Track, Copy MIDI Pattern · Optimize Sample Gain · Linear / Equal Power Crossfade · Display Seconds, Sample, Beats Units · Display Stereo Channels, Mono Sum.
- **Parámetros extendidos:** MIDI Mono Mode y Mono Mode Bend Range (48).
- Al pasar por una perilla, su nombre cambia por el valor. Doble clic en un valor: se escribe.

| Control | De fábrica | Recorrido |
|---|---|---|
| LFO Rate | 4,80 Hz | …35 Hz; sincronizado, notas (1/8) |
| LFO Fade | 0 ms, Fade In | 0–9999 |
| LFO Phase, Waveform | 0°, Triangle | Sine, Triangle, Saw, Square, Random, Random Smooth |
| Bipolar, Mode, Key Trigger | Bipolar, Poly, ON | |
| Coarse, Fine | 0 | ±24, ±50 cent |
| Glide | 0 ms | 0–5000 |
| Env Depth (Pitch) | 0 | ±1200 cent |
| Bend Range, Key Tracking | 2, ON | |
| Filter | apagado, LP 12dB Lush | 22 tipos |
| Cutoff, Reso, Drive | 100, 0, 10 % | |
| Env Depth (Filter), Keyscale | 0 % | ±100 %, 0–100 % |
| Pan, Volume | 0, 0 dB | –60…+6 dB |
| Polyphony | 8 | Mono, 1–8, 16, 32, 64 |
| Envolventes | Pitch AD, Filter ADSR, Amp ADSR; 0 ms | A, H, D y R 0–10000 ms |
| Vel de Amp | 30 dB | mínimo 0; el máximo, 48, es supuesto |

**Tipos de envolvente:** AD, AR, ADSR, AHDSR; en One Shot y Slice, AD, A, ADS, AHDS.
**Fuentes:** None · Maximum, Random · LFO 1 y 2 · las tres envolventes · Key (supuesto: el menú se vio cortado), Velocity, Velocity Inverted, Pitch Bend, Aftertouch · Mod Wheel y controladores.
**Destinos:** Sample Start y End, Loop Start, End y Position, Flex Speed · Pitch, Glide Time, Filter Cutoff, Resonance y Drive, Volume, Pan · Rate, Fade y Phase de cada LFO · A, H, D y R de cada envolvente · All Env Time Stages.

## El sonido, medido
- **Cutoff:** de 20 Hz a 20 kHz, igual para el oído: `20 · 1000^x`.
- **Lush:** ladder de cuatro polos, oído tras 1, 2, 3 o 4 (6 a 24 dB). Realimentación 5,9 × Reso; oscila sola desde el 67 %. Pierde graves al subir Reso, `1/(1+k)`. **Fat** los devuelve.
- **Creamy:** filtro de estado variable, amortiguación `1,45 · (1 − r²)`. **Sharp:** lo mismo, con `1,85 − 2r`, y más caída cerca de 20 kHz.
- **Gritty:** dos polos con la resonancia en tabla; oscila desde el 80 %.
- **Edgy:** ladder que no oscila: `k = 3,9r` y ganancia `1 + 1,1r`.
- **Envolvente:** ataque en línea recta. La caída baja los mismos dB por segundo y llega al Sustain justo al acabar Decay. Sustain al 50,2 % son −7,0 dB (un solo punto medido: `s^1,168`).
- **Fuerza:** con Vel en 30 dB, la fuerza 64 suena 9,9 dB por debajo de la 127. La curva entre medias es supuesta.
- **Pitch al 100 %** en la matriz son 1200 cents (lo escribe Logic).

### Comparado con nuestro motor
Mismo ruido, mismas notas y mismos ajustes; error medio de la respuesta:

| Filtro | Error |
|---|---|
| LP Lush, barrido de Cutoff | 0,0–0,4 dB hasta el 80 %; 1 dB arriba del todo |
| LP Lush y Edgy, barrido de Reso | 0,0–0,4 dB hasta el 67 % |
| Creamy, Sharp, BR | 0,3–1,3 dB |
| Gritty, Peak | 0,6–2 dB hasta el 75 % |
| Resonancia extrema, oscilando | 3–12 dB: sin igualar |
| HP 24dB Edgy | Bien donde se oye; por debajo del corte, Logic deja pasar más |

La envolvente coincide en 0,02 dB. 64 voces con filtro van 3,5 veces más rápido que el tiempo real.

LP 6dB y 18dB Lush, LP 24dB Fat y BP Sharp no se exportaron: salen de la familia medida.

## Supuesto, por medir
Drive · curva de Release y de lo que cae hasta cero · curvas de las envolventes de Pitch y Filter · curva de la fuerza · alcance de los destinos que no son Pitch ni el filtro · fase y sentido del LFO, notas de la sincronía y su mínimo.

## Lo que falta
Slice, Recorder, Flex, Follow Tempo, Snap, historial, exportar, vista en estéreo y el resto del engranaje. El crossfade solo actúa en Loop Forward. El LFO sincronizado sigue el tempo solo si el anfitrión lo manda.

## Para repetir las medidas
Exportar desde Logic con Normalize apagado. **La muestra tiene que estar en el disco del Mac:** desde la carpeta compartida, Logic corta las notas o exporta silencio. Con Velocity en la matriz y 16 notas de fuerza 7 a 127, cada exportación da 16 medidas.
