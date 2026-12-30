# ES1

Sintetizador analógico con suboscilador, cuatro filtros y dos repartidores de modulación. VST3, en `plugins/es1` (30-12-2026). Estudiado en Logic Pro 13 con 43 exportaciones; capturas en `referencias/logic13-mac/es1/`.

**Estado:** instalado y probado dentro de OpenLogic: se carga, suena, y el sonido de fábrica exportado se comparó con Logic. **Falta oírlo.** Mover perillas y guardar solo se probó con el probador.

## Controles
Nombres y valores de fábrica, en `plugins/es1/plugin.cc`, tomados de *View ▸ Controls*. **No están:** *Sub Osc Wave ▸ External* y *LFO Wave ▸ EXT* (necesitan una entrada de audio) ni *MIDI Mode*.

## El sonido, medido
- **Oscilador:** triángulo, sierra o pulso de 50 a casi 0 %. El pulso más fino es el 0,5 % del ciclo más 2,5 muestras a 48 kHz.
- **Suboscilador:** cuadradas que cambian donde cae la sierra; la de −2 octavas sube a la vez que la de −1. **Wave 1** = 2/3 de la de −2 y 1/3 de la de −1; **Wave 2** = 1/4 y 3/4.
- **Osc Mix:** 0 % es el oscilador y 100 % el sub, en línea recta.
- **La mezcla satura** con la curva de siempre, `q − 4q³/27`, tope 0,368. **Drive** le da de 1 a 8,94 veces, en línea recta, y luego baja hasta 3 dB (exponente 1,5).
- **Filtro:** ladder de cuatro polos, oído tras el 2.º, 3.º o 4.º. `20 · 1000^Cutoff` Hz, sin pasar de unos 18 kHz. k = 5,86 · Resonance; lo que vuelve satura en 0,368. **Classic, 18 y 12 dB** pierden graves con la resonancia; **Fat** los conserva.
- **Key Follow:** al 100 %, 0,972 octavas por octava, centro en la tecla 64.
- **ADSR via Vel:** la fuerza va recta entre los dos punteros. **Level via Vel:** recta entre sus cuadrados y con la fuerza al cuadrado.
- **AGateR:** el volumen sube la mitad en su tiempo y sigue subiendo solo. **GateR:** abre de golpe. El filtro usa siempre el ADSR.
- **LFO:** uno para todas las voces. Pitch: ±80 % de la frecuencia con el **cuadrado** de la cantidad (la cuadrada, solo hacia arriba y 100 %). Pulse Width ±0,49 del ciclo, Mix ±0,5, Cutoff ±0,25 de su recorrido, Resonance ±1 y Volume ±1, en proporción. *Random* es *S&H* suavizado.
- **Mod Envelope:** a la izquierda cae desde la cantidad (en Pitch, +100 % de la frecuencia) y a la derecha llega desde abajo; una décima parte en su tiempo. En medio, constante. **Filter FM:** el triángulo del oscilador mueve Cutoff 0,62 de su recorrido.
- **Glide:** en frecuencia, nueve décimas en su tiempo. En Legato, solo entre notas ligadas.
- **Analog:** al 100 % solo se midió +1,5 centésimas fijas y ±0,3 de baile. **Filter Boost:** 10 dB menos a la entrada y más a la salida (del manual; sin resonancia no cambia nada, y así se midió).
- **Chorus:** los de ES E.

## Comparado con Logic
Onda contra onda (−30 dB es un 3 % de la señal, −60 un 0,1 %):

| Ajuste | Resto, dB |
|---|---|
| Triángulo, sierra, pulso y subosciladores | −43 a −63 |
| Pulso más fino | −25 a −39 |
| Los filtros a la mitad, sin resonancia | −43 a −49 |
| Resonance al 50 % | −26 a −42 |
| Resonance al 100 % | −10 a −27 |
| Drive al 100 % | −62 a −67 |
| Drive al 50 % con Resonance al 50 % | −22 a −37 |
| Envolventes y los tres modos | −44 |
| LFO a Mix, Cutoff, Resonance y Volume | −31 a −63 |
| Filter FM | −15 a −23; armónicos a 0–2 dB |
| **De fábrica, exportado desde OpenLogic** | −22 a −38; volumen a 0,5 dB |

## Supuesto, por medir
Mod Envelope a destinos que no sean Pitch y Filter FM (se les dio el alcance del LFO) · cómo se reparten Hz y notas en Rate, y la lista de notas de *sync* · recorridos de Tune, Glide y Bender Range, y Out Level hasta +6 · Filter Boost con resonancia · los tres Chorus se copiaron de ES E sin compararlos aquí · Voices con una sola voz.

## La ventana
Dibujada por código, a 1232 × 742 puntos al 200 %. Los deslizadores con dos punteros (`Spot::also`, en la base común) toman el más cercano al pulsar.
