# ES E

Sintetizador de cuerdas y pads, de ocho voces, VST3, en `plugins/es-e` (30-12-2026). Estudiado en Logic Pro 13; capturas en `referencias/logic13-mac/es-e/`.

**Estado:** instalado y probado dentro de OpenLogic: se carga, suena y lo exportado se comparó con Logic. **Falta oírlo.** Mover perillas y guardar solo se probó con el probador.

## Controles
| Control | De fábrica | Recorrido |
|---|---|---|
| Octave | 8' | 4', 8', 16' |
| Wave | Saw | Saw, y PW de 50 a 100 % de medio en medio |
| Cutoff, Resonance | 35,433, 6,299 % | |
| Filter Env Depth | 24 % | ±100. En el panel, AR Int |
| Filter Vel, Volume Vel | 53, 10 % | |
| Attack, Release | 240 ms, 1280 ms | 0–10000 ms |
| Modulation | Chorus I | Off, Chorus I, Chorus II, Ensemble |
| Volume | −0,8 dB | mínimo supuesto, −60 |
| LFO Speed | 1 Hz | 0,02–20 supuesto, como ES P |
| Vib/PWM | 6 % | |
| Bend Up, Bend Down, Tune | 12, Linked, 0 ct | supuesto como en ES M |

## El sonido, medido
- **Oscilador:** sierra, o pulso que sube donde cae la sierra. PW 100 % no es silencio: queda un pico de 2,5 muestras a 48 kHz. Satura antes del filtro con la misma curva que ES P: `q − 4q³/27`, q = x / 0,368.
- **Filtro:** ladder de cuatro polos oído tras el segundo (12 dB). Sigue al teclado 0,486 octavas por octava, con centro en la tecla 64. No abre más de 16 kHz y pierde 0,054 dB por kHz.
- **Resonancia:** k = 5,96 · Resonance. Lo que vuelve es la salida menos la mitad de la entrada, saturado en 0,369 con esa misma curva.
- **Envolvente:** Attack y Release, para el volumen y el filtro. El ataque apunta al doble y se corta al llegar; Release quita 20 dB en su tiempo.
- **Fuerza:** como en ES P. En el volumen, `1 − (1 − (1 − v)²)(1 − f²)`; en el filtro, proporcional.
- **LFO:** triángulo que empieza arriba, uno para todas las voces. En la sierra mueve la frecuencia ±80 %, **con el cuadrado de Vib/PWM** (al 6 % de fábrica, ±0,3 %); en el pulso, el ancho ±0,49 del ciclo, y cada ancho se decide al acabar el pulso anterior.
- **Paso alto** a 20 Hz.

### Modulation
Cada lado es mitad directo y mitad una copia retardada, sin realimentación. El retardo va en triángulo, con las esquinas suavizadas:

| | Retardo, ms | Velocidad | Izquierda y derecha |
|---|---|---|---|
| Chorus I | 1,18 ± 1,13 | 0,5 Hz | opuestas |
| Chorus II | 1,74 ± 1,69 | 0,833 Hz | a un cuarto de vuelta |
| Ensemble | 1,46 ± 1,02 y ± 0,32 | 0,5 y 5,6 Hz | opuestas |

Son relativos a la señal directa. LFO Speed no los cambia.

## Comparado con Logic
Onda contra onda (−30 dB es un 3 % de la señal, −60 un 0,1 %):

| Ajuste | Resto, dB |
|---|---|
| Sierra y cuadrada, filtro abierto | −34 a −48 |
| Cutoff al 50 % | −61 a −74 |
| Lo mismo, exportado desde OpenLogic | −61 a −72 |
| Resonance al 50 y 100 % | −27 a −46 |
| Envolventes y fuerza | −37 a −65 |
| Chorus I, II y Ensemble | −15 a −38; al empezar la nota, hasta −11 |
| De fábrica, con la nota ya subida | −22 a −48 |

El pulso a PW 100 % queda en −24 dB (en las demás notas se mezcla la cola de la anterior y no se puede comparar así). De fábrica las notas se pisan por Release y la fase de cada oscilador es libre, así que al empezar no son comparables.

## La ventana
Panel generado por código, a 952 × 442 puntos al 200 %. Pulsar otra vez el Chorus elegido lo apaga; en Logic no se ha comprobado. El botón pequeño pone AR Int en el centro.
