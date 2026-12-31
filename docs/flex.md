# Flex Time y Flex Pitch

Para el usuario es **lo más importante**: quien enseña Logic lo pone por delante de todo. Aquí está lo que hace Logic, visto en los videos `v1` y `v2` (ver `videos-logic11.md`), y al final cómo se hace en OpenLogic.

Capturas: `referencias/logic11/video/g-flex-*`.

## 1. Por qué gusta (dicho)
- *Todo lo que está en la pista sale en el mismo editor*, aunque sean muchos audios, con sus huecos. NewTone abre uno solo.
- *Se hace el cambio en tiempo real. No tienes que exportar el audio*, ni arrastrarlo de vuelta, ni crear archivos.
- *Las notas ya vienen hechas* al activarlo.
- *Lo que haces abajo se refleja arriba al instante*, y al revés.
- Lo que más usa: **Flex Pitch y Flex Time Monophonic**, sobre todo con voces, y también con guitarras.

## 2. Encenderlo
| Paso | Qué pasa |
|---|---|
| Botón Flex de la barra de Tracks | Azul al encender. Cada cabecera de audio gana su botón Flex y debajo un menú con el modo; las pistas bajas crecen para que quepa |
| Botón Flex de la cabecera | Enciende la pista. El modo que elige Logic lleva `(automatic)`: `Slicing (automatic)` |
| Botón Flex del editor, con la pista apagada | Aviso: **Do you want to turn on Flex for track "Audio 1"?** *This is needed to access Flex editing.* Cancel / Turn on Flex |
| Apagar el botón de Tracks | Las regiones se ven normales; **las ediciones siguen sonando**. Se hace al acabar, para no mover nada sin querer (v2 26:44) |

En el Inspector, *Flex & Follow* pasa a On y *Freeze Mode* a Source Only.

### Modos
Flex Pitch | Flex Time: Automatic, Monophonic, Slicing, Rhythmic, Polyphonic, Speed (FX), Tempophone (FX)

| Modo | Parámetros en el Track inspector |
|---|---|
| Slicing | Fill Gaps ✓, Decay 0.5 s, Slice Length 100 % |
| Monophonic | Percussive ☐ |
| Flex Pitch | Formant Track 0.00, Formant Shift Off, Formants *Process Always* |

Pasar de Flex Pitch a Flex Time pregunta si dejar en suspenso las ediciones de tono; vuelven al regresar a Flex Pitch. Los marcadores de tiempo y las notas se guardan por separado.

## 3. Flex Time
| Cosa | Aspecto |
|---|---|
| Fondo de la región | Azul casi negro, `#151e28` (cabecera normal, `#c4defb` si está elegida) |
| Onda | Azul medio, `#3a6ea5` aproximado |
| Transitorio detectado | Línea vertical **de rayas**, tenue |
| Marcador | Línea fina azul claro, con un cabezal arriba en forma de escudo (recto y en punta por abajo) |
| Marcador que se arrastra | Cabezal casi blanco y un `⊗` en la cabecera de la región, encima de él |
| Tramo **comprimido** | Onda **blanca** |
| Tramo **estirado** | Onda **gris** `#a0a0a0` aproximado |
| Tramo sin cambios | Azul |

El color se queda al soltar: de un vistazo se ve qué está tocado (guitarras en v2 24:02).

### Cursor
| Dónde | Mitad de arriba | Mitad de abajo |
|---|---|---|
| Lejos de todo | raya con `+`: crea un marcador | tres rayas con `+`: crea **tres** marcadores (los vecinos y el centro) |
| Cerca de un transitorio o marcador | marcador con onda debajo: lo mueve | igual |

Lo de las mitades es **inferido**: se ven los dos cursores, no la frontera exacta. Coincide con el manual de Logic.

### Mover
1. Un clic pone un marcador donde está el cursor, o en el transitorio cercano. No cambia el sonido.
2. Al arrastrarlo, el audio se estira **solo hasta el marcador de cada lado**. Sin vecinos, hasta el borde de la región.
3. Truco de quien enseña: antes de mover, **un clic al lado para poner un ancla**; así lo demás no se mueve.
4. Mientras se arrastra no se ve el cabezal, y el LCD da la posición del marcador.
5. El `⊗` borra el marcador.
6. Uso típico: ampliar mucho, mirar el pico y la línea del tiempo, y llevar el pico hasta ella.

## 4. Flex Pitch
### El editor
- A la izquierda, un teclado vertical de fondo claro con `C1`, `C2`… Las teclas de las notas elegidas se tiñen de azul.
- Fondo `#1c2024` y `#23272b` alternando teclas negras y blancas; fuera de las regiones, más oscuro.
- La onda, detrás, en gris azulado (`#38424e` aprox.), **a una altura fija** que no depende de la nota. En estéreo salen dos.
- **Nota:** caja del alto de una tecla, azul oscuro con borde negro; elegida, azul vivo `#5aa5fa`. Si la pista es de otro color, notas y onda lo siguen (en gris y blanco en v1 1:08, con la pista en Mute).
- Si está desafinada, la caja se dibuja **corrida hacia arriba o abajo** de su tecla y se marca con un filo negro dónde cae la tecla. Con Pitch Correction a 100 encaja.
- **La curva** del tono real va encima, en línea fina clara, y une notas en los portamentos.
- En Tracks se ve cada nota como un bloque: **el alto dice cuánto desafina**, hacia arriba o hacia abajo de una línea central. Al corregirlas se quedan en una línea.
- Un clic en vacío no hace nada; un marco (azul translúcido) elige varias.

### Los seis puntos (`g-flex-pitch-etiqueta`)
Aparecen al pasar por la nota: tres arriba y tres abajo.

| | Izquierda | Centro | Derecha |
|---|---|---|---|
| **Arriba** | Pitch Drift (inicio) | Fine Pitch | Pitch Drift (final) |
| **Abajo** | Gain | Vibrato | Formant Shift |

Se arrastran en vertical, con una etiqueta: `Vibrato 19%`, `Pitch Drift 0,00`, `Fine Pitch 0`, `Formant Shift −130`. La de Gain dice `Gain +2,6 dB` (visto en Logic 13). Vibrato al 100 % es el original; a 0, recto; negativo, invertido.

### Mover una nota
- Arrastrar en vertical, con el cursor de mano: sube **de semitono en semitono**. Etiqueta `Position 1 1 3 41` y `Pitch C2`.
- La fila donde caerá se aclara de lado a lado y dos líneas finas marcan principio y final.
- **Suena la nota** mientras se arrastra (se mueven los medidores con el proyecto parado).
- En horizontal mueve la nota en el tiempo, estirando lo de los lados.
- Con Scale Quantize puesto, **salta las notas que no son de la escala** (v1 5:39–5:50).

### Inspector del editor
`Audio 1 / All Regions Selected`, `6 notes selected / in …`, `One note selected / in …`

| Parámetro | Qué hace |
|---|---|
| Time Quantize, `Q`, Strength 100 | Lleva las notas a la rejilla |
| Scale Quantize: tónica (Off, C, C#, D…), escala, `Q` | Lleva a la escala y limita el arrastre |
| Pitch Correction 0–100 | Cuánto se acerca cada nota al centro de su tecla. *Para que estén en la mitad* |
| Gain | Volumen de la nota, centro en 0 |

Los valores se aplican a lo elegido; sin nada elegido, a todas.

### Una toma nueva
Sale sola en el editor, en su sitio, como un **bloque azul liso** (`#2c4463`). Hay que volver a pulsar Flex para analizarla; después se ven las dos con su hueco (v1 6:18–6:58).

### ARA
*Subo esa nota, le cambio el vibrato o el timing y se refleja en tiempo real, sin guardar nada ni crear más archivos.* Es lo que hay que conseguir: el audio original no se toca.

## 5. Cómo se hace en OpenLogic
**Compilado y probado el 26-12-2026** con una melodía sintética, midiendo el archivo rebotado:
- Flex Pitch: una nota de 220 Hz subida tres semitonos quedó en 261,7 Hz; otra 25 centésimas alta quedó en 0 con Pitch Correction a 100. Sin chasquidos y sin tocar el original.
- Flex Time Monophonic: una nota movida 0,15 s conserva su altura.
- Cerrar y reabrir conserva las ediciones.

**El 29-12-2026, comparado con Logic 13 sobre las mismas voces:** en Flex Pitch, menos de 3 cents de diferencia mediana por nota (al final de un Pitch Drift, hasta unos 50 en el peor 10 %); el mismo color al mover formantes; y los seis modos de tiempo con el mismo reparto de frecuencias. **Falta oírlo.**

### La idea
Lo que se hace con Flex es **una propiedad más de cada región** (`flex`, un texto). Por eso se guarda con el proyecto, se copia, se parte y se deshace con ella, y el archivo de audio no se toca. Un hilo aparte prepara solo los trozos cambiados; mientras tanto se sigue oyendo lo anterior.

| Archivo | Qué hace |
|---|---|
| `libs/ardour/flex_dsp.cc` | Encontrar afinación, notas y transitorios; rehacer la voz con otra altura o duración |
| `libs/ardour/flex.cc` | Estado de cada región, hilo, sonido de cada modo, onda estirada |
| `libs/ardour/audioregion.cc` | La propiedad y la lectura: pone los trozos cambiados encima de lo leído. Al exportar espera a tenerlos |
| `gtk2_ardour/logic_flex.cc` | Modo por pista, Show/Hide Flex, marcadores, regiones de Tracks |
| `gtk2_ardour/logic_flex_editor.cc` | Editor de Flex Time y Flex Pitch |

### Modos
| Modo | Cómo suena |
|---|---|
| Flex Pitch, Monophonic | Periodo a periodo de la voz (PSOLA); sirve para una sola nota a la vez |
| Polyphonic | RubberBand; con **Complex**, su motor nuevo (R3) |
| Rhythmic | Corta en los transitorios, deja el golpe intacto y repite la cola (Loop Length, Decay, Loop Offset) |
| Slicing | Cada corte a su velocidad; Fill Gaps rellena con la cola |
| Speed (FX) | Como una cinta: cambia también la altura |
| Tempophone (FX) | Granos, con Grain Size y Crossfade |

### Estirar la región entera (30-12-2026)
- **`Alt` + arrastrar un borde** estira la región con el modo Flex de su pista, sin ventana. Con Speed (FX), más larga suena más grave. Sin Flex en la pista crea un audio nuevo con el último algoritmo elegido en Time Stretch. Las MIDI también se estiran.
- `FlexState::extra`: cuánto después de `hi` acaba su sonido. `end ()` = `hi + extra`. Es el último campo del estado y solo se escribe si no es cero, así que los proyectos anteriores no cambian.
- `AudioRegion::source_length` da `end ()` si está estirada: por eso puede durar más que su archivo. Al leer el proyecto, `other_length_than_source` evita que Ardour la recorte.
- Al apagar Flex (pista o casilla de la región) vuelve a la duración de su audio; al encenderlo, a la estirada. *Reset Flex Edits* también quita el estirado.
- Límite: del 10 al 1000 % del archivo.
- **Probado:** Speed (FX) por los dos bordes, al doble y a la mitad; el sonido es el original ralentizado (1,99 veces más largo, 11,9 semitonos más grave, sin silencio al final); Undo, Redo, apagar y encender Flex, guardar y reabrir; pista sin Flex; y el borde sin `Alt`, que recorta. **Sin probar:** los demás modos, Flex Pitch, cortar o estirar dos veces una estirada, MIDI y Bounce.
- **Falta:** la curva de ganancia de la región no se estira con ella; después de estirar no se puede descubrir más audio por la derecha. En `.logicx`, la duración se lee y se escribe desde el 31-12-2026 (sin compilar).
- **Marcadores en Flex Pitch** (31-12-2026, sin compilar): sujetan el tiempo también en ese modo, como en Logic, donde las notas dejan sitio (`FlexState::map`). Un proyecto de antes con ediciones de Flex Time y ahora en Flex Pitch pasará a oírlas. *Reset* los quita en los dos modos.

### Transponer la región (31-12-2026, sin compilar)
`FlexState::transpose`, en cents, detrás de `extra`; solo se escribe si no es cero. Flex Pitch y Monophonic, con PSOLA; Polyphonic, con RubberBand; en los demás modos se transpone el audio antes de cortarlo. En estos no se sabe si Logic suena igual, ni qué hace con los formantes.

### Diferencias con Logic
- **Falta:** Smart Tempo de la región (antes Flex & Follow), con File Tempo, Is a Loop y Speed; *Analyze Audio for Flex Editing*; la caja fantasma de Formant Shift; y elegir otras teclas del editor.
- En Tracks el `⊗` sale junto al cabezal del marcador, no en el título de la región. En el editor sí sale en el título.
- En Tracks las notas de Flex Pitch solo se ven; se editan abajo.
- En vez de los cursores propios de Logic se dibujan las líneas que creará el clic, con su `+`.
- Doble clic en un punto de la nota lo deja como se cantó. Al mover una nota, el primer movimiento decide si es de tono o de tiempo.
- Límites: Pitch Drift ±24 semitonos, Fine Pitch ±50 centésimas, Vibrato de −400 a 600 %, Gain ±30 dB y Formant Shift ±1200.
- El modo de la pista no se deshace; las ediciones sí.

### Qué probar primero
1. Una voz: Flex Pitch, subir una nota un semitono, soltarla y reproducir. Sin chasquidos en los bordes.
2. Flex Time Monophonic: clic a cada lado y arrastrar el del centro.
3. Deshacer, guardar, cerrar y abrir. Debe sonar igual.
4. Rebotar antes de que termine de preparar el sonido.
5. Apagar el botón de Tracks: la edición se sigue oyendo.
6. Fluidez al desplazarse con muchas regiones con Flex.

## 6. Logic 13 en vivo y comparación (26-12-2026)

Probado en Logic con una melodía de cuatro notas con vibrato (ES1, rebotada) y comparado **leyendo** `flex_dsp.cc`, `flex.cc`, `logic_flex.cc` y `logic_flex_editor.cc`. Las columnas de OpenLogic están puestas al día el 28-12-2026, leyendo el código. Capturas `20` a `39` de `referencias/logic13-mac/`.

**El algoritmo de Logic no se puede ver:** no es público. Lo que sigue compara lo que hace, y las mejoras salen de leer el nuestro.

### Modos y parámetros
El menú: Flex Pitch | *Flex Time* – Automatic (Polyphonic), Monophonic, Slicing, Rhythmic, Polyphonic, Speed (FX), Tempophone (FX). El modo detectado va **entre paréntesis tras Automatic**; en la cabecera nosotros escribimos `Slicing (automatic)`; en el menú, igual que Logic 13. Elegir un modo enciende Flex. Sin elegir, la cabecera muestra `Monophonic` apagado [20].

| Modo | Parámetros en Logic 13 | OpenLogic |
|---|---|---|
| Flex Pitch | Formant Track 0.00, Formant Shift off, Formants Process always | Igual |
| Monophonic [34] | Percussive ☐ | Igual |
| Slicing [35] | Fill Gaps ☑, Decay **inf** s, Slice Length 100 % | Igual |
| Rhythmic [36] | Loop Length 50 %, Decay inf s, Loop Offset 0 ms | Igual, por oír |
| Polyphonic | Complex ☑ | Igual, por oír |
| Speed (FX) | – | Igual |
| Tempophone (FX) [37] | Grain Size 49.00 ms, Crossfade 100 % | Igual, por oír |

Todos llevan además Freeze Mode: Source Only.

### Los seis puntos, medidos
Píxeles de captura; uno vale 1,32 puntos reales. La sensibilidad es aproximada.

| Punto | Unidad y etiqueta | Por píxel | Límite visto | OpenLogic |
|---|---|---|---|---|
| Pitch Drift [28] | Semitonos, `0,54`, `-1,06` | 0,026 | Llegó a 10,80 sin tope | Semitonos, ±24 |
| Fine Pitch [23] | Cents | ~0,2 | ±50 (sin forzar) | ±50 |
| Gain [26] | `Gain +2,6 dB` | 0,13 | **±30 dB** | ±30, 0,1 por punto, con signo |
| Vibrato [24, 25] | % sobre 100 | ~2,7 | **−400 y 600 %** | −400 a 600, 2 por punto |
| Formant Shift [27] | Entero, `244`, `−306` | ~2,6 | No buscado | ±1200, 2 por punto |

- La etiqueta sale al pasar y viaja con el punto; al arrastrar se esconden los demás.
- **Pitch Drift** gira sobre el centro de la nota: solo se curva esa mitad. El nuestro usa la misma forma (`1 − 2u` y `2u − 1`).
- **Formant Shift:** mientras se arrastra sale una **caja fantasma** desplazada y se oculta la curva. No lo tenemos.
- **Gain:** la onda del editor se reescala en vivo.
- El formante pedido se recorta por dentro a 0,4–2,5 (−1586 a +1586 cents); ±1200 cabe.

### Notas
| Logic | OpenLogic |
|---|---|
| Encontró exactamente 4 notas en 1–2 s, sin partirlas por el vibrato | Comparado el 29-12: el mismo semitono el 94–95 % del tiempo en una voz en seco y el 80 % en una producida. Logic parte en más notas las oscilaciones lentas |
| Las notas llevan el color de la pista; la elegida, verde vivo en esta | Igual: color de la pista |
| La curva une las notas con una línea fina de portamento | Curva dentro de la nota |
| Arrastrar en vertical: globo `Position: 1 2 4 202.` y `Pitch: D#2`, y la curva se queda atrás hasta soltar [31] | Globo igual, sin los dos puntos |
| Mover o recortar **estira las vecinas** y el final de la región queda fijo [32] | Igual: `move_notes` y `map` |
| Scale Quantize actúa al elegir la tónica. En Do mayor, Re♯ sube a Mi | Igual: en un empate exacto sube |
| Pitch Correction corrige el centro y **no aplana el vibrato** | Igual: solo cambia `fine` |

**Menú de una nota** [29]: Set to Original Pitch, Set to Perfect Pitch, Reset Pitch Curve, Reset All. **En vacío** [30]: Set all to Perfect Pitch, Set all to Original Pitch, Reset All. Los dos están en OpenLogic.

### Flex Time
- Marcador: línea blanca con cabeza del color de la pista. Al pasar, un círculo `✕` en el título de la región y **una cápsula gris con lo que se ha movido** desde su sitio [39]. La cápsula también está en OpenLogic.
- Comprimido **blanco**, estirado **gris**: igual que en `logic_flex.cc:445`.
- Slicing deja una línea plana en el hueco al estirar.
- **Menú contextual** [38]: Reset Manual Flex Edits, Reset All Flex Edits, Slice at Flex Markers, Slice at Transient Markers. Después, los submenús normales de región. Reset All Flex Edits se pulsó y no se vio cambio: sin confirmar.
- Pasar de Pitch a Time [33]: *Do you want to suspend all Flex Pitch edits?* / *Switching to Flex Time mode Flex Pitch will suspend all your pitch edits until you return to Flex Pitch mode.* / ☐ *Don't ask again* / Cancel, OK. El nuestro es igual; la casilla vale hasta cerrar el programa.
- Los cambios de **tiempo y de Gain** hechos en Flex Pitch **se conservan** al pasar a Flex Time. Los nuestros se guardan por separado: revisar.

### El algoritmo: qué hacemos y cómo mejorarlo
Lo que ya está bien: YIN con camino de menor coste para la afinación, reparto en notas que ignora el vibrato, marcas de periodo por parecido, y PSOLA con formantes independientes. Es el método correcto para una voz sola.

Los puntos 1, 2, 3, 4, 5, 7, 9 y 10 están programados y **falta oírlos**. El 8 sigue igual (65 a 1050 Hz) y del 6 no consta que se haya hecho. La columna «Antes» es el estado del 26-12-2026.

| # | Antes | Problema | Mejora |
|---|---|---|---|
| 1 | Polyphonic y Rhythmic usan el motor **antiguo** de RubberBand | Suena más borroso en acordes | Activar `OptionEngineFiner` (R3). El programa ya se compila con RubberBand 3 y `editor_timefx.cc:296` ya lo usa. Tarda más: ofrecerlo como **Complex** |
| 2 | Rhythmic estira todo con RubberBand | Logic **repite la cola** de cada golpe: Loop Length, Decay, Loop Offset | Cortar en transitorios, dejar intacto el ataque y repetir el último tramo con fundido. Slicing ya tiene la base |
| 3 | ~~Vibrato multiplica toda la desviación~~ | Era lo correcto: Logic hace lo mismo | Repuesto, con la rampa entre notas pegadas |
| 4 | Entre notas el cambio se promedia en unos 24 ms | Dos notas ligadas corregidas en sentidos opuestos pueden dar un salto brusco | Alargar el paso según el portamento original y fundir más despacio cuando la voz es continua |
| 5 | Una zona es sonora o no; los límites son bruscos | Consonantes `s`, `f`, `ch` con zumbido o cortes | Guardar cuánto de sonora es cada parte y no transponer lo agudo del ruido |
| 6 | PSOLA salta o repite periodos enteros al estirar | Zumbido por encima de ~150 % | Alternar entre periodos vecinos en vez de repetir el mismo |
| 7 | Las consonantes se estiran igual que las vocales | La dicción se arrastra | Proteger ~30 ms tras cada transitorio y repartir el estiramiento en la vocal. En Monophonic, con **Percussive** |
| 8 | Afinación entre 65 y 1050 Hz | Un bajo (41 Hz) o un silbido no se detectan | Bajar a ~40 Hz con ventana más larga y subir a ~2000. Vale la pena probarlo con bajos |
| 9 | Tempophone con ventana fija | No tiene sus dos controles | Grain Size y Crossfade; solo cambia `hop` y la ventana |
| 10 | Slicing: la cola va y viene en 60 ms, con Decay 0,5 s | Puede sonar a temblor en huecos largos | Decay hasta infinito y cola más larga con fundido cruzado |

La detección automática nunca elige Rhythmic. En Logic la melodía monofónica salió como `Automatic (Polyphonic)`; la nuestra elegía Monophonic. Con la voz del usuario Logic también eligió Polyphonic, y desde el 27-12-2026 hacemos lo mismo.

### Visto en Logic y programado el 27-12-2026
Probado en Logic 13 con `Audio 1.wav`, sobre una copia que después se deshizo.

| Qué hace Logic | En OpenLogic |
|---|---|
| **Vibrato** multiplica **toda** la desviación respecto al centro de la nota (medido el 29-12 con tonos conocidos: 200 % dobla, 0 % aplana, −100 % invierte), con 4,5 ms de retraso. Solo se apaga en la unión con otra nota pegada. Límites **−400 y 600 %** | Igual |
| *Create MIDI Track from Flex Pitch Data* está en **Edit**. La región tiene el sitio, la duración y el nombre del audio, y la velocidad sigue el volumen | Igual, con lo editado. 127 la nota más fuerte y unos 3,5 menos por dB (correlación 0,96 en 23 notas) |
| **Complex** viene marcado, y **Decay** en `inf` | Igual en lo nuevo |
| Freeze Mode: Source Only o Pre Fader. Al encender Flex pasa a Source Only | Se elige y se guarda. Lo usa el botón Freeze de la cabecera; visto en Pre Fader, falta Source Only |
| Casilla **Flex** en la región; en *More*, Smart Tempo, File Tempo, Is a Loop y Speed | Solo la casilla |

Del manual de Apple: Formants (*Process always*, *Keep Unvoiced Formants*), Percussive, Rhythmic (Loop Length, Decay, Loop Offset) y que Slicing corta en los transitorios. Todo programado.

*Flex & Follow* se llama ahora **Smart Tempo** (Off, On, On + Align Bars, On + Align Bars and Beats). **Falta:** la región tiene que cambiar de duración con el tempo, y aquí no puede durar más que su archivo.

Criterio propio, sin poder ver el de Logic: 30 ms de paso entre notas ligadas, 30 ms protegidos en Percussive y el fundido de Rhythmic.

El manual dice que Automatic elige Monophonic en audio monofónico, pero en las dos pruebas eligió Polyphonic. Manda lo visto.

### Cómo saber si mejora
Con el mismo audio en los dos programas:
1. Una frase de voz: subir una nota 1, 3 y 5 semitonos; estirar otra al 150 % y al 200 %.
2. Vibrato al 0 % en una nota con portamento.
3. Una guitarra rasgueada en Polyphonic y una batería en Rhythmic, un 20 % más lentas.
4. Rebotar los dos, igualar el volumen y compararlos sin saber cuál es cuál. Medir además la afinación y el sitio de los ataques.

Los rebotes de Logic salen del Mac emulado. Hecho el 29-12-2026 lo que se mide; **falta la escucha a ciegas**.
