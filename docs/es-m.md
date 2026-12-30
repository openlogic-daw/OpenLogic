# ES M

Primer plug-in VST3 propio (30-12-2026), en `plugins/es-m`. Estudiado en Logic Pro 13; capturas en `referencias/logic13-mac/es-m/`.

**Estado:** compila solo en unos 12 segundos. Instalado y probado en OpenLogic 0.6.0 el 30-12-2026: lo encuentra al abrir, suena, se mueven sus perillas, cambia de tamaño y se guarda con el proyecto. **Sin oírlo y sin probar en FL Studio.**

## Controles
| Control | De fábrica | Recorrido |
|---|---|---|
| Glide | 22,6 ms | 0–5 s |
| Octave | 16 | 8, 16, 32 |
| Saw/Square Mix | 0 % | |
| Cutoff, Resonance | 34,6 %, 50,4 % | |
| Filter Decay | 2,40 s | 1 ms–6 s (máximo supuesto) |
| Filter Env Depth, Velo | 27 %, 65 % | |
| Volume Decay | 6,05 s | 0–10 s; al máximo no cae |
| Volume Velo | 9 % | |
| Overdrive | 0 % | |
| Volume | 0 dB | mínimo supuesto, −60 |
| Pitch Bend Up, Down | 12, Linked | 0–24 supuesto |
| Tune | 0 ct | ±50 supuesto |

En Logic, los tres últimos y el nombre exacto de cada uno solo se ven en *View ▸ Controls*.

## El sonido, medido
- **Una voz.** Si se ligan dos notas, cambia el tono con Glide y las envolventes siguen; si no, empieza de nuevo y sin Glide.
- **La mezcla satura:** `m − 0,266 m³`. Por eso la sierra se curva y la cuadrada no. Al 50 % es una sierra una octava más grave. **La cuadrada suena una octava por debajo.**
- **Filtro de 18 dB:** tres polos de un ladder de cuatro. Sigue al teclado 0,77 octavas por octava. En C1 con Octave en 16, `5,5 Hz · 2^(10,15 · Cutoff)`.
- **Resonancia:** lo que vuelve es la salida menos el 79 % de la entrada, saturado en 0,515; así no pierde graves.
- **Envolventes:** caen 20 dB (o 1/10 de lo que abren el filtro) en el tiempo de Decay. Depth usa la misma escala que Cutoff.
- **Fuerza:** en el filtro, proporcional; en el volumen, al cuadrado. Volume Velo cuenta como `1 − (1 − v)²`, igual que en ES P.
- **Al soltar:** unos 1000 dB por segundo. **Paso alto** a 20 Hz.
- **Overdrive:** después de la envolvente, y recorta en 0 dB.

### Comparado con Logic
Onda contra onda, con la fase incluida, en C1, C2 y C3 (−30 dB es un 3 % de la señal):

| Ajuste | Resto, dB |
|---|---|
| Sierra | −43 · −34 · −41 |
| Mix al 50 % | −43 · −34 · −41 |
| Cutoff al 50 % | −37 · −38 · −38 |
| Resonance al 60 % | −25 · −34 · −29 |
| Resonance al 100 % | −24 · −31 · −25 |
| De fábrica, C1 a C4 | −23 a −40, volumen a 0,5 dB |

El Overdrive al máximo se parece menos en los armónicos altos (hasta 8 dB) y solo se midió junto con Resonance al 100 %. Si el metrónomo está encendido, sale en el bounce de Logic: apagarlo antes de medir.

## La ventana
El panel se genera por código, sin imágenes de Apple. Arrastrar mueve; Mayúsculas, más fino; doble clic o Alt, valor de fábrica; rueda, a pasos; clic derecho, tamaño de 50 a 300 %. Se abre al 150 %. La tipografía es la condensada de Windows, no la de Logic.
