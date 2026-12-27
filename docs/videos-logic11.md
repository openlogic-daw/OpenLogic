# Logic Pro 11 en un Mac real: tres videos

> Esto es el resumen por temas. El registro minuto a minuto, sin resumir, está en [videos-logic11-completo.md](videos-logic11-completo.md).

Fuente: tres grabaciones propias del 26-12-2026 (1920 × 1080 a 60 fotogramas por segundo) en las que un usuario con experiencia enseña Logic Pro 11 en un MacBook Pro.

| Nombre | Duración | Contenido |
|---|---|---|
| **v1** | 11:54 | Proyecto nuevo, grabar, Flex, Library, abrir un proyecto grande |
| **v2** | 31:55 | Regiones, Piano Roll, Mixer, plug-ins, Step Sequencer, Settings, Flex, arranque, Live Loops |
| **v3** | 1:07 | Menús del Mixer |

Cómo leerlo:
- **Medido**: contado fotograma a fotograma, error de ±17 ms. **Visto**: sale en pantalla. **Dicho**: lo explica quien enseña. **Inferido**: deducción nuestra.
- `v2 3:12` es el minuto del video. Las capturas están en `referencias/logic11/video/`, recortadas a la ventana de Logic. Lo tapado en gris es un nombre personal.
- Su Logic está en español. Aquí se usan los nombres ingleses; los marcados con (?) son traducción nuestra **sin confirmar** con una captura en inglés.
- **El rosa es el color de acento de su macOS.** Logic trae azul: OpenLogic se queda en azul.
- Se ha descartado lo que es de la llamada: ventanas encima, escritorio, otros programas y acercamientos de pantalla.

## 1. Lo que cambia respecto a lo que teníamos

| Tema | Antes | Ahora |
|---|---|---|
| `M` de una pista callada por otra causa | 1100 ms por ciclo, a criterio | **~745 ms encendida y ~745 vacía**, sin fundido. Cuadra con los ~730 del video de SEIDS |
| `R` al grabar | Alterna dos rojos, a criterio | **Rojo fijo** los 3,9 s que dura la grabación (v1 3:50) |
| LCD al grabar | «Logic 13 lo deja normal» | En Logic 11 el fondo se tiñe un poco de rojo: `#1f2227` → `#22171b` |
| Medidores | Caen un 10 % por fotograma, a criterio | **11,8 dB por segundo**; la marca de pico se queda **800 ms** |
| Aviso, al abrir | Se pasa «muy poco» de tamaño | Se pasa **un 13–16 %** y se asienta; 267–333 ms en total |
| Ventana de plug-in | Sin animación, a criterio | **Confirmado**: 1 fotograma al abrir y al cerrar |
| Ventanita de progreso en oscuro | Diseño propio | **Vista** (apartado 2) |
| Arranque sin proyecto | Sin ver | **Medido** (apartado 2) |

### Colores medidos en las 10 capturas del usuario (26-12-2026)
Paneles gris medio, sin Liquid Glass en ninguna parte. Menús 0x323534 y elegido 0x1464cf. Tracks: carril 0x2e2e2e, el elegido 0x363636, compases 0x393939, separador 0x262626. Los editores siguen oscuros.

## 2. Arranque y carga

Es un Mac rápido y Logic ya se había abierto antes: son una referencia, no una obligación.

### Abrir Logic sin proyecto (medido, v2 29:17)

| Momento | Desde el clic |
|---|---|
| Clic en el Dock | 0 |
| Aparece la tarjeta de inicio | 1,1 s |
| Desaparece | 1,95 s (visible unos 0,8 s; en v1, 0,7 s) |
| Sale **Choose a Project** | **2,45 s** |

- Todo aparece y desaparece en 1 fotograma. **No sale la ventanita de progreso** si no hay proyecto.
- Tarjeta oscura (`k-splash`): fondo hacia `#2c282c`. Dentro cambia el texto de estado, sin animación: «Updating information about…», después «Scanning Sampler Instruments».
- Si falta la última interfaz de audio, el aviso sale al irse la tarjeta (v1 2:58), con dos botones: abrir Settings u OK.

### Proyecto vacío (medido, v1 3:05)

Clic en Choose → ventana principal en **0,4 s** → Create New Track en **0,8 s**, con toda la ventana oscurecida por el velo.

### Abrir un proyecto existente (medido)

| Caso | De cerrarse el anterior a verse el nuevo |
|---|---|
| v1 10:27, más de 39 pistas | 1,38 s |
| v2 22:11 | 0,75 s |
| v2 25:26 | 1,43 s |

1. Si hay otro abierto, pregunta si cerrarlo; si tiene cambios, si guardarlos.
2. La ventana anterior se cierra del todo.
3. Sale la ventanita de progreso, sola sobre el escritorio.
4. La ventana nueva aparece **entera en 1 fotograma**. Cabezal y ciclo terminan de colocarse unos 150 ms después.

### Ventanita de progreso oscura (`k-progreso`)

- Unos 307 × 80 px de video. Barra de título `#373239` con `Logic Pro` centrado y sin botones; cuerpo `#2c2a2b`.
- Barra muy fina, carril `#3f3f3f`; apenas avanza.
- Debajo, a la izquierda, el nombre de lo que carga entre comillas: `"Channel EQ"`. Queda vacío a ratos.
- Al crear varias pistas sale un panel parecido con la cuenta: «Creating tracks… 1 of 5» (?).

## 3. Animaciones medidas

| Elemento | Qué hace | ms |
|---|---|---|
| Aviso, abrir (`k-aviso-crece`) | Empieza muy pequeño y casi transparente; en unos 150 ms supera un 13–16 % su tamaño y vuelve | 267–333 |
| Aviso, cerrar | De golpe | 1 fotograma |
| Menú, submenú y lista emergente, abrir | De golpe | 1 fotograma |
| Menú, elegir | La fila parpadea y luego se funde todo | fundido de 100–170 |
| Settings: abrir y cambiar de pestaña | Contenido y **alto de la ventana** cambian de golpe, con «Show Animations» activado | 1 fotograma |
| Ventana de plug-in; Mixer; Details del selector | De golpe | 1 fotograma |
| Separador entre pistas y editor | Sigue al cursor | – |
| Cortar una región al soltar otra encima | De golpe | 1 fotograma |
| Etiqueta de ayuda al soltar | Se funde | visto a medias |
| `M` implícita | Letra turquesa / vacía, sin fundido | ~745 + ~745 (716–800) |
| Medidor | Sube al instante; de −6 a unos −50/−60 dB en 4,05 s | ~11 dB/s |

La caída de los medidores coincide con Settings ▸ View ▸ Mixer: *Return Time* en IEC Type I (11,8 dB/s, la recomendada) y *Peak Hold* en 800 ms. El menú permite cambiar los dos.

## 4. Regiones (v2 2:09–4:36)

### Mover (`a-region-mover`)
- La original se queda en su sitio, oscurecida. La copia sigue a la rejilla, semitransparente: se ve lo que tapa.
- Línea vertical blanca al inicio de la región.
- Etiqueta: `Move Region`, posición y diferencia, duración, pista de destino y cuántas pistas se ha movido. **Lo que cambia va en blanco; lo que no, en amarillo pálido.**

### Soltar encima de otra: la parte tapada se borra (`a-region-corte`)
Con *Drag: No Overlap*, la región de debajo se **recorta**, o se **parte en dos** si la nueva cae en medio. Los restos conservan el nombre. Al apartar después la de encima, el hueco se queda.

**Es imprescindible para el usuario.** Ya está en el código (`Editor::logic_resolve_overlaps`, en `editor_openlogic.cc`) y, leyéndolo, cubre los cuatro casos: tapar el principio, el final, el centro o toda la región. No se ha probado en esta revisión.

### Bordes
| Zona | Cursor | Etiqueta |
|---|---|---|
| Borde derecho, abajo | Dos flechas | `Length Change`: posición, duración y diferencia |
| Borde derecho, arriba | Loop | `Loop Stop` y `Repetitions: 3+` |

Las repeticiones enseñan las notas más apagadas que la original y una muesca en cada unión.

### Pegar, abrir y ampliar
- Pegar va al cabezal **y a la pista seleccionada**. En el video se pega por error en otra pista por eso mismo.
- Doble clic o `E` abren y cierran el editor. Un audio abre el Audio Track Editor.
- Crear una nota después del final **alarga la región sola** hasta el compás siguiente (v2 4:26).
- Con varias regiones de la pista, el Piano Roll las enseña seguidas en la misma rejilla.

## 5. Grabar (`k-grabar`, v1 3:48–3:57)

1. Al pulsar Record, el botón y Play se encienden (rojo y verde) y la `R` pasa a rojo fijo, sin armar la pista antes.
2. Cuenta previa: el LCD muestra el compás **0**, tiempos 1 a 4, con el fondo rojizo.
3. Desde el compás 1, **el cabezal es rojo** y la región crece en rojo oscuro con la onda clara.
4. Al parar, la región pasa a azul, queda seleccionada y el LCD vuelve a su color.

## 6. Piano Roll

### Edit (`b-piano-roll-edit-trim`)
Undo, Redo, Undo History…, Delete Undo History | Cut, Copy, Paste, Paste Replace, Paste at Original Position, Delete | Select ▸, Repeat ▸, Length ▸, Split ▸, Join Notes, Move ▸, Trim ▸, Transpose ▸ | Copy MIDI Events…, Delete MIDI Events ▸

- **Length:** Double, Halve, Change… (?)
- **Trim:** quitar solapes con selección, adyacentes (`\`) o repetidas | inicio o final de la nota hasta el cabezal (`⌘[`, `⌘]`) | final hasta la nota seleccionada o la siguiente (*Force Legato*, `⇧\`), con o sin solape.

### Functions
Time Handles `⌃T` | Quantize `Q`, Undo Quantize `⌥⌘Q`, incluir eventos que no son notas | Mute `⌃M`, pedal a duración, canal MIDI por voz, insertar ajustes MIDI del instrumento | MIDI Transform ▸ | Lock / Unlock SMPTE Position

### View
Link ✓ | One Track, Selected Regions ✓ | Hide Local Inspector `⌥⇧I`, Drum Names, Note Labels | Region Transposition ✓, Set Note Color ▸, Scroll in Play | Secondary Ruler, Show Global Tracks `G`, Configure Global Tracks… `⌥G`

### Clic derecho en vacío (`b-piano-roll-clic-derecho`)
Create Note | Paste, Paste at Original Position | Select All, Select Overlapped Notes, Select Muted Notes, Deselect All | Region Colors, Velocity Colors ✓, MIDI Channel Colors | Scroll in Play

### Snap y herramientas (`b-piano-roll-snap-y-herramientas`)
- **Snap:** Snap to Grid ✓ | Smart ✓, Bar, Beat, Division, Ticks, Frames | de 1/1 a 1/64 | tresillos | igual que Time Quantize | valor absoluto o relativo ✓ | automatización.
- **Herramientas:** Pointer, Pencil, Eraser, Finger, Scissors, Glue, Mute, Quantize, Velocity, Zoom, Automation Select, Automation Curve, Brush. Son 13.
- **Quantize:** Off | 1/1 a 1/64 | tresillos | Swing A–F de 1/16 y de 1/8 | grupos irregulares y mixtos.
- **Flecha `⌄` al final de un menú largo:** indica que sigue; el menú se desplaza al ponerse encima. **El usuario pidió expresamente recordarla.**
- **Botón Catch** (?): seguir al empezar a reproducir ✓, seguir al mover el cabezal ✓, seguir el contenido con Catch y Link activos.

### Otras pestañas
- **Score** (`i-score`): papel crema, notas negras, paleta de símbolos en el inspector.
- **Smart Tempo** (`i-smart-tempo`): al principio, un mensaje y un botón para analizar. Después: LCD pequeño, tira general, notas y marcas de tiempo naranjas que se arrastran.

## 7. Menús generales

### File (`h-menu-file`)
New `⇧⌘N`, New from Template… `⌘N`, Open… `⌘O`, Open Recent ▸ | Close `⌘W`, Close Project `⌥⌘W`, Save `⌘S`, Save As… `⇧⌘S`, Save a Copy As…, Save as Template…, Revert to ▸ | Project Alternatives ▸, Project Management ▸, Project Settings ▸ | Page Setup…, Print | Movie ▸ | Import ▸, Export ▸, Bounce ▸, Share ▸

- **Open Recent:** 10 proyectos con icono y, al final, Clear Menu.
- **Import:** Logic Projects…, Live Loops Grid…, Audio File… `⇧⌘I`, MIDI File…, MusicXML… | Final Cut Pro XML…, AAF…, proyecto desde ADM BWF…

### Logic Pro
About | Settings ▸, Control Surfaces ▸, Key Commands ▸ | Sound Library ▸, Provide Feedback, Logic Remote, MainStage | Services ▸ | Hide, Hide Others, Show All | Quit `⌘Q`

### Clic derecho en la cabecera de pista
Reassign Track ▸ | cuatro tipos de pista nueva (`⌥⌘A`, `⌥⌘S`, `⌥⌘U`, `⌥⌘X`), New Track With Duplicate Settings `⌘D` | Rename Track `⇧↩`, Delete Tracks `⌘⌫` (**dice cuántas**: «Delete 4 Tracks»), Delete Unused Tracks `⇧⌘⌫` | Create Track Stack… `⇧⌘D`, Flatten Stack `⇧⌘U` | Hide Selected `⌃H`, Hide Unselected, Unhide All `⌃⇧H`, Toggle Hide View `H` | Assign Track Color…, Assign Track Icon… | Track Header Components ▸, Configure Track Header… `⌥T`, guardar, aplicar y restaurar valores por defecto

**En la zona vacía** (`h-menu-lcd-y-cabecera`, derecha): solo pistas nuevas, borrar sin usar, ocultas y configuración.

### Flecha del LCD (`h-menu-lcd-y-cabecera`, izquierda)
Beats & Project ✓, Beats & Project (Large), Beats & Time, Beats & Time (Large), Beats, Time, Custom | Open Giant Beats Display, Open Giant Time Display | Use SMPTE View Offset | Customize Control Bar and Display…, Apply Defaults, Save As Defaults. El clic derecho en el LCD da solo las tres últimas.

### Varispeed
Botón `−+` naranja. El LCD añade la velocidad resultante en naranja junto al tempo. Menú: Speed Only, Varispeed (Speed and Pitch) ✓, Varispeed and MIDI. Cambia todo lo que suena, en directo.

## 8. Mixer y plug-ins (`j-mixer`)

- **Audio FX:** No Plug-in ✓ | *Recent*: los cinco últimos | categorías (Amps and Pedals, Delay, Distortion, Dynamics, EQ, Filter, Imaging, Metering, Modulation, Multi Effects, Pitch, Reverb, Specialized, Utility) | Audio Units ▸. En OpenLogic, el último sería VST ▸.
- **Output:** Stereo Output, No Output, Output ▸, Bus ▸ | Stereo Pan, Balance, Binaural.
- **Group:** Open Group Settings…, No Group ✓, Group 1: (new).
- **Ranura bajo el cursor:** tres zonas: encender, abrir la ventana y cambiar de plug-in.
- **Reordenar** (`c-plugin-reordenar`): la ranura arrastrada sigue al cursor, semitransparente. La original se queda en su sitio. El destino se marca con una **línea negra** entre ranuras, o con un **borde blanco** si se está encima de una. Al soltar, todo se recoloca de golpe.
- **Insertar entre dos:** al pulsar justo encima de una ranura sale la línea y se abre el menú.

### Ventana de plug-in
- Cabecera oscura, punto rojo para cerrar, **nombre de la pista** como título; el del plug-in va abajo.
- Encendido azul, preset, `‹ ›`, Compare (azul si hay cambios), Copy, Paste, Undo, Redo, View 100 %, enlace y Side Chain.
- **Menú Side Chain:** Internal ✓ | Audio ▸, Input ▸, Inst ▸, Bus ▸, con todas las pistas.
- Borde blanco fino cuando tiene el foco.

### Compressor (`c-compresores`)
- Siete modelos: Platinum Digital, Studio VCA, Studio FET, Classic VCA, Vintage VCA, Vintage FET, Vintage Opto. Cada uno cambia **todo el panel**, y también el sonido (dicho).
- Threshold, Ratio, Make Up, Auto Gain, Knee, Attack, Release, Auto; Limiter; Distortion (Off, Soft, Hard, Clip); Mix; Input y Output Gain. Vista Meter o Graph; página Side Chain u Output.

### Amp Designer (`c-amp-designer`)
Es de lo que más valora quien enseña. En OpenLogic se cubre con VST.

## 9. Flex
Completo en [flex.md](flex.md). Al soltar un marcador, lo comprimido se queda en blanco y lo estirado en gris.


- Botón Flex en la pista. La primera vez, un aviso pregunta si activarlo para esa pista.
- **Modos:** Flex Pitch | Flex Time: Automatic, Monophonic, Slicing, Rhythmic, Polyphonic, Speed (FX), Tempophone (FX).
- **Flex Time:** onda más oscura y transitorios punteados. Un clic crea un marcador; arrastrarlo estira **solo hasta los marcadores vecinos**. Tracks y editor cambian a la vez.
- **Flex Pitch** (`g-flex-pitch`): cada nota es una caja con su curva de afinación encima de la onda. Seis puntos de control: afinación fina, deriva inicial y final, vibrato, ganancia y formante. Etiquetas como `Vibrato 19%`.
- **Inspector:** Time Quantize, Strength, Scale Quantize, Pitch Correction (a 100 aplana la curva) y Gain.
- Lo recién grabado sale como un bloque azul hasta que se analiza.
- Todo se edita sin exportar, como con ARA. Flex Pitch más Flex Time Monophonic es el centro de su forma de trabajar (dicho).

## 10. Library (`i-library`)

- Icono grande y nombre arriba; al pasar por encima salen flechas de anterior y siguiente y un botón en el centro.
- **Un clic aplica el sonido a la pista seleccionada:** cambian a la vez nombre, icono y plug-ins.
- Pistas de audio e instrumento enseñan categorías distintas.
- Arrastrar un patch a las pistas **no funcionó** en este Logic 11. En OpenLogic se mantiene: al usuario le gusta.

## 11. Step Sequencer (`d-step-sequencer`)

- Color por tipo de fila: bombos magenta, cajas y palmas naranja, platos turquesa, timbales verde. Los pasos apagados llevan el mismo color muy oscuro.
- Cabecera de fila: desplegar, icono, `M S`, ritmo, girar `◁▷` y subir o bajar `∧∨`. Al desplegar salen Velocity, Repeat, Note y Octave.
- El paso que suena es una **columna con borde claro**. Un clic enciende o apaga; arrastrar pinta.
- **Edit Mode:** Velocity / Value ✓, Gate, Tie, Note, Octave, Loop, Repeat, Chance, Offset, Step Rate, Skip.
- **Functions:** grabación en vivo ▸ | transponer | borrar paso, fila, valores o patrón | aleatorio por fila o todas ▸ | plantilla por defecto.
- **Ritmo:** de 4 a 1/64, con tresillos (T) y puntillos (D). **Escalas:** Off, mayores, modos, menores, pentatónicas…

## 12. Live Loops (`k-live-loops-grabar`)

- Al pasar por una celda vacía de una pista armada sale un círculo oscuro con un punto rojo.
- Clic: la celda se vuelve rojo oscuro con cabecera rosada y **cuenta los tiempos**, 1 a 4. Al empezar a grabar, un círculo rojo se llena como un reloj.
- Al lanzar otra celda, la que graba termina y queda verde, con contorno.
- Quantize Start: 1 Bar. Escenas numeradas abajo. Cell Inspector con modo, inicio, longitud, loop y grabación.

## 13. Ventanas

### Choose a Project (`f-choose-a-project`)
- **Barra lateral traslúcida**: New Project, Recent, Live Loops Grids, Tutorials, Demo Projects, Project Templates, My Templates.
- *Recent* usa como miniatura una imagen del propio proyecto, en cuatro columnas.
- *Details* solo en New Project y Project Templates: rejilla, tempo con Tap, tonalidad, compás, **entrada y salida por separado**, muestreo, fotogramas, Spatial Audio y formato surround. Al abrirlo, la ventana crece de golpe.
- Doble clic equivale a Choose. Lo que falta descargar lleva una flecha y desactiva Choose.

### Create New Track (`f-create-new-track`)
- Cuatro tarjetas: MIDI verde, Pattern violeta, Session Player mostaza, Audio azul. La elegida se tiñe de su color. Cada una **recuerda su última opción**.
- El campo del número de pistas ya tiene el foco. Los detalles cambian según el tipo.
- *Guitar or Bass* activa patch, Library e Input Monitoring; *Mic or Line* los deja apagados.

### Avisos
Verticales, de vidrio oscuro: icono centrado, título en negrita y texto pequeño. Dos botones van en fila; tres, apilados, con Cancel separado.

### Settings (`e-settings`)
Una ventana con 11 pestañas de icono y subpestañas en píldora. El alto se ajusta al contenido. **Son los valores de quien enseña**, no siempre los de fábrica.

| Pestaña | Lo más útil |
|---|---|
| **General** | Acción al abrir; 10 copias automáticas; 100 pasos de deshacer; botón derecho (asignable, herramientas, menú contextual ✓, ambos); zonas de clic del puntero (Fade, Marquee, Quick Swipe); qué editor abre el doble clic; Cycle, Catch, Notifications, Accessibility |
| **Audio ▸ Devices** | Core Audio, salida, **entrada distinta de la salida**, buffer 128, latencia resultante (7,5 ms ida y vuelta, 2,9 de salida), retardo de grabación, hilos, suma en 64 bits. Apply solo se activa si algo cambia |
| **Audio ▸ resto** | Automatización exacta, monitorización, Dim −20 dB, compensación de latencia, Low Latency Mode con límite de 5 ms, crossfade de 20 ms, asignación de E/S, MP3 |
| **Recording** | Tipo de archivo y bits (AIFF, 24); al grabar encima: MIDI *Merge*, audio *Create Take Folder*, Replace *Region Erase* |
| **Automation** | Mover la automatización con las regiones (nunca, siempre, preguntar); rampa de 200 ms; Write pasa a Touch |
| **View ▸ General** | Ayudas ✓, animaciones ✓, cabezal ancho, inspectores grandes, C3 Yamaha |
| **View ▸ Tracks** | Color de pista, región y marcador; fondo oscuro; rejilla automática |
| **View ▸ Mixer** | Abrir el plug-in al insertarlo ✓, recientes en el menú ✓, tiempos de los medidores |
| **Otras** | MIDI, Score, Movie, Control Surfaces, My Info, Advanced (*Enable Complete Features*) |

## 14. Ideas para OpenLogic

1. **Modo con el aspecto anterior.** El usuario dijo en la llamada que quiere un modo para volver a la interfaz de Logic 11: barra superior gris clara (cerca de `#a0a0a0`) con LCD oscuro. Escrito: Settings ▸ View ▸ Appearance.
2. Probar el recorte de No Overlap en sus cuatro casos.
3. Valores medidos: `M`, `R`, botón Record, medidores y avisos están **compilados, sin comparar con los tiempos medidos**. El LCD rojizo al grabar queda fuera, porque Logic 13 no lo tiñe.
4. Entrada y salida de audio en dispositivos separados, si el motor de Windows lo permite. Sin mirar.
5. Flecha `⌄` en los menús que no caben: escrita (`logic_glass.cc`).

## 15. Los 22 puntos que se querían ver

| Estado | Puntos |
|---|---|
| **Vistos** | Arrastrar una región, medidores, parpadeo de `M`, abrir desde cero, clic derecho en cabecera y en Piano Roll, abrir y cerrar plug-ins, Step Sequencer, Settings |
| **A medias** | Grabar (sin mirar el metrónomo), Piano Roll (sin arrastrar velocidad), Mixer (sin mover fader ni crear envío), menús superiores (solo Logic Pro y File), efectos de botón, LCD (solo sus menús), Live Loops (sin lanzar escenas) |
| **Sin ver** | Tomas y Quick Swipe, Smart Controls, `⇧P`, `⌘J` con regiones, ancla, puntos de automatización, soltar en Drum Machine Designer. Tampoco Project Settings. El clic derecho en regiones **sí** se ve (v1 6:28) |
