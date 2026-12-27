# Lo que explicó el usuario de palabra (27-12-2026, dos videos)

Dos grabaciones de pantalla con su voz, Logic Pro 13 (emulado) al lado de OpenLogic: 7 minutos de edición y 5 del Browser. Aquí va lo que dijo y qué se ha escrito.

> **Compilado el 27-12-2026 y probado en parte.** Qué se ha visto y qué no: `pendientes.md`, «Escrito tras los dos videos con voz».

## Video 1: edición y Flex

| Lo que dijo | Escrito |
|---|---|
| Las regiones de audio de Logic son menos saturadas | Azul medido en Logic, `tones ()` en `logic_draw.cc` |
| Al arrastrar el cabezal, Logic calla y vuelve al soltar; OpenLogic sigue sonando («eso está mal») | `logic_hush ()` / `logic_unhush ()` en `editor_openlogic.cc` |
| El cursor cambia de forma sobre las regiones; en Logic siempre es la flecha | `editor_mouse.cc`, `editor_canvas.cc`. Marquee por zonas, apagado: opción `logic_marquee_zones` |
| Activar Flex Pitch es confuso | Los audios que entraban en una pista con Flex se quedaban sin él: ahora lo reciben solos. Pasos de Logic, abajo |
| Al editor de pista le faltan controles («tiene que tener todos») | Menús Edit, Functions y View, Zoom to Fit y zoom vertical en `logic_flex_editor.cc` |
| Flex Pitch, «exactamente lo más parecido», también la detección | Colores, borde y etiqueta de las notas. Detección comparada con Logic y ajustada: ver abajo |
| Falta la pestaña Archivo | Pestaña **File**, `logic_audio_file.cc`. No destructiva |
| Al traer un audio, Logic enseña *Create New Track using:* y una región fantasma | `logic_track_drop.cc`: Quick Sampler (Original y Optimized), Drum Machine Designer y un sampler con una zona por nota. Sample Alchemy sale apagado |
| Las repeticiones de un loop se ven más apagadas y con un pico | Al soltar quedaban iguales que la original: ahora se apagan y llevan el pico (`is_loop_copy ()`) |

## Video 2: Browser y biblioteca

| Lo que dijo | Escrito |
|---|---|
| La letra de OpenLogic se ve mucho más fina | Peso y tamaños como en Logic, filas de 24 px |
| En Logic se ensancha arrastrando el borde, y estrecho deja solo los iconos | Borde arrastrable, de 320 a 900 px; por debajo de 505 px, solo iconos |
| Categorías de Logic; *Locations* sobra | All, Loops and One-Shots, Instruments, Effects, Plug-in Presets y Sound Library. *Locations*, fuera |
| Logic separa loops y one-shots por la carpeta | Igual: «Apple Loops» o «Loops», y «Samples» o «One-Shots». Si no lo dice, el dato interno del AIFF |
| Buscar «808 hi-hat» en Logic se portaba raro | Se escribió *808 hithat*, que no existe. Se copia la búsqueda de Logic: abajo |
| **Sound Library, «súper importante»**: ventana con cuadros, Preview, Remove y descripción | `logic_sound_library.cc`. Remove manda a la papelera, tras confirmar. Ventana aparte, con sus tres botones |

### Sus sonidos
`Escritorio\Samples`: 879 archivos, 332 MB. 26 son `.aaz` y no se pueden leer. Ninguno trae datos de loop: salen como one-shots. Hay que añadir la carpeta una vez con el `+` del Browser.

### Decidido
- Las portadas y los textos de Apple no se copian: tienen derechos y el repositorio es público. Un paquete puede llevar su `cover.png` y su `info.txt`; si no, se genera un dibujo.
- No se descargan paquetes de Apple.

## Flex Pitch con el mismo audio en los dos
`Audio 1.wav`, 12 s de voz. Las notas de Logic, leídas de su editor tras *Ajustar todo al tono original* (deshecho después); las de OpenLogic, pasando el audio por `flex_dsp.cc` fuera del programa. Se comparan 24 notas de Logic; fuera quedan las que el usuario había estirado y las que no cabían en la vista.

| | Antes | Ahora |
|---|---|---|
| Notas iguales | 22 de 24 | 22 de 24, y otra a 5 centésimas (F3 +45 en vez de F#3) |
| Error medio del inicio | 49 ms | 25 ms |
| Nota inventada en el silencio | 1 | 0 |

Las 22 no son las mismas: ahora sale el A3 de 2,1 s, que se perdía. Sigue faltando un F3 de 0,1 s.

Lo aprendido de Logic, ya en `FlexDSP::notes`:
- El deslizamiento pertenece a la nota **a la que va**.
- La nota empieza con su consonante y dura hasta la siguiente si el silencio entre ellas es corto (menos de 0,2 s).
- Un pico de unos 70 ms, lejos del tono, es otra nota.

## Regla: igual que Logic
Dicho por el usuario: OpenLogic tiene que ser **100 % igual**. Que algo de Logic resulte confuso no es motivo para cambiarlo.

### Encender Flex, paso a paso
1. Con Flex apagado, el editor no enseña el menú del modo, y la cabecera pone `Monophonic` en gris.
2. Botón Flex del editor: *Do you want to turn on Flex for track…?*
3. *Analyzing transients…*, con barra, `×` y el texto de cancelar.
4. Queda en automático. Con esta voz eligió **Polyphonic**: antes OpenLogic elegía Monophonic por criterio propio.
5. Menú del editor: Flex Pitch | Flex Time automático (Polyphonic), y `Flex Time - ` con cada modo. El botón pone `Flex Time - Polyphonic`; la cabecera, `Polyphonic (automatic)`.
6. Al elegir Flex Pitch, ventana de dos barras: el material y el archivo, con *Pitch Analysis*.

### Buscar en el Browser
- Al escribir sale una lista: *Search* (el nombre contiene…), *Properties* y *Sound Packs*. **La lista de sonidos no cambia todavía.**
- Con Intro o un clic, lo elegido pasa a ser una etiqueta encima de la lista, y el campo se vacía.
- Se cumplen todas las etiquetas a la vez. El texto se busca tal cual, seguido. El `×` de la derecha las quita todas.

## Falta
- [ ] Probar lo que queda: arrastrar un audio, loops, colores, cursor y silencio del cabezal.
- [ ] Repetir la comparación de Flex Pitch con otras voces: solo se ha hecho con una.
- [ ] Comparar el sonido al mover notas: aquí solo se miraron las notas detectadas.
- [ ] Botones de automatización y de salida MIDI en la barra del editor de pista.
- [ ] En Logic la cabecera no pasa a `Flex Pitch` hasta acabar el análisis; aquí cambia al momento.
- [ ] Comprobar en inglés: *Name contains "…"*, *Flex Time - Automatic (…)*, *Analyze Audio Material* y *Pitch Analysis* (traducidos del español).
- [ ] Qué hace Logic al pulsar una etiqueta de la búsqueda, y al cancelar un análisis (aquí la pista vuelve a como estaba).
- [ ] Botones de la cabecera del Browser (enlace y el siguiente).
- [ ] Pestaña File: ciclo, salida MIDI y Snap.
- [ ] Segunda herramienta de la barra del editor de pista.
- [ ] Sample Alchemy.
- [ ] Los loops de proyectos anteriores se ven y se tratan como copias normales: no llevan la marca nueva.
