# Pendientes de OpenLogic

Al 31-12-2026, con la 0.7.0 publicada. Detalle de lo que queda por arreglar, comprobar o programar. **El estado general y el orden de trabajo están en `resumen-cambios.md`, que manda si algo no coincide.** Reunido de `fallos.md`, `logic13-en-vivo.md`, `logic13-plugins.md`, `flex.md`, `logic13-video-usuario.md`, `logic13-video-explicado.md` y `ardour-cambios.md`. Al terminar algo, se marca aquí y el detalle se anota en su documento.

- **Por arreglar:** falla, visto en el programa.
- **Por comprobar:** ya está programado y compilado, pero nadie lo ha visto funcionar.
- **Por programar:** no existe todavía.
- **[x] Hecho:** compilado y visto funcionar en una copia de un proyecto.
- **[~] A medias:** compilado y visto en parte; se dice qué falta por ver.

## 1. Por arreglar

### Urgente
- [x] **COFFEEPUN dejaba la pista muda al abrir un proyecto.** Ahora suena al abrir, sin apagarlo y encenderlo. Se perdía la petición de reinicio del plug-in mientras cargaba su estado (`vst3_plugin.cc`). Sin mirar aparte: un Bounce recién abierto.

### Pulir la interfaz (30-12-2026)
Hecho y visto: cabecera que flota, estirado en vivo, región MIDI, cursores y zoom. Medidas en `logic13-en-vivo.md`.
- [ ] **Zoom:** 114 fps; el resto va a 144. Lo que queda es dibujo.
- [ ] Desplazamiento vertical: de 106 a 137 fps según la prueba. Ver por qué varía.
- [x] Varias regiones a la vez: título para varias y un círculo rojo con cuántas son, al mover y al copiar. El título inglés, `Move Multiple Regions:`, está sin confirmar. La línea de pista solo sale si cambian de pista.
- [ ] Arrastrar la cabecera con varias pistas elegidas: aquí solo flota la que se agarra.
- [ ] Título inglés de la etiqueta de estirar. Puesto `Stretch:`; en Logic se vio en español, *Estirar*.
- [ ] Fundidos con el puntero: aquí salen cuadros en las esquinas al pasar; en Logic la opción viene apagada.
- [ ] El cursor no cambia al pulsar `Alt` sin mover el ratón.

### Normal
- [x] **Separate MIDI Events** muestra su progreso. Además separa todas las regiones elegidas (antes, solo la primera) y el menú ya no queda dibujado detrás. Sigue cargando un instrumento por altura y región: con dos regiones salen ocho pistas, sin compartirlas.
- [x] **Undo tras Separate MIDI Events** quita también las pistas creadas, y Redo las vuelve a crear. Visto con cuatro Serum 2: deshacer tarda 3–4 s, porque los descarga.
- [x] **OTT.dll, Serum.dll, Xpand!2.dll, dblue_Crusher.dll y dblue_TapeStop.dll.** Los detecta solos. Vistos en el programa: Xpand!2 suena, también al reabrir; por dblue Crusher y TapeStop pasa el sonido; OTT mueve sus medidores; Serum abre y pide su número de serie. De OTT y Serum se usa la versión de 64 bits.
- [~] **Submenús `More`** borrados, con lo útil en su sitio de Logic. Vistos: Freeze (Pre Fader), Track Alternatives (New y cambiar entre dos) y arrastrar pistas dentro y fuera de un Track Stack. Sin ejecutar una a una: Freeze en Source Only, Remove Fades, Lock SMPTE Position, Search and Select Track, Create Marker for Region Selection. El menú de una selección de rango, Show Inactive y Delete Inactive: hechos el 29-12-2026.
- [~] **`Open Movie`** sin programa externo. Visto: abrir, pista con miniaturas, ventana que sigue al cabezal, Import Audio from Movie, Remove Movie y reabrir el proyecto. Export Audio to Movie, hecho el 29-12-2026. Falta sacar la película del proyecto.
- [~] **Multi-Output de los instrumentos:** MONSTER Drum funciona bien, dicho por el usuario el 29-12-2026: ya no es un fallo. La opción *Multi-Output* del menú sigue apagada; queda como función por hacer, sin prioridad. Si se hace, como Logic: los efectos solo en las salidas 1-2 y un botón `+` que añade un Aux por clic. La prueba anterior, con 16 salidas, paró el programa más de medio minuto.
- [~] **ASIO y WASAPI en vez de MME.** Hecho: ASIO de partida, WASAPI si no hay ASIO, panel del controlador, latencia en Settings. Si no abre al arrancar sale Settings ▸ Audio, y al cerrarlo se reintenta y después se prueba WASAPI; con el programa abierto solo hay un aviso. MME y DirectSound se pueden elegir todavía. Visto en el programa: arranca en ASIO, el búfer sigue al panel, WASAPI graba limpio. Falta: probar una interfaz de verdad, desenchufarla y el paso a WASAPI cuando ASIO no abre.
- [x] **FL Studio ASIO:** cerrado por el usuario (28 y 29-12-2026). El ruido del micrófono (fifine) era del controlador; ASIO sigue de partida.
- [~] **Lo grabado cae tarde:** 56 ms con WASAPI a 512, siempre igual. Windows declara menos retardo del real (unos 105 ms medidos, 49 declarados). `Recording Delay` hecho y medido el 29-12-2026; falta que se ajuste solo. Sin prioridad.
- [x] **Record sin ninguna `R`** graba en la pista elegida, como Logic. Probado el 29-12-2026.
- [x] **Undo de mover pistas:** arreglado y visto el 29-12-2026.

### Enseñado por el usuario el 27-12-2026
Detalle en `logic13-video-usuario.md`.
- [x] **La región grabada va pegada al cabezal**, también encima de otra región, donde quedaba tapada.
- [x] Al parar de grabar sale directamente el nombre final.
- [x] Clic derecho bajo las cabeceras: menú de Logic. Faltan New Session Player y los tres de valores de usuario.

### Encontrado y arreglado al probar (27-12-2026)
- [x] Las notas graves no se dibujaban en Tracks si otra región de la pista usaba otras alturas.
- [x] La ventana de un plug-in se abría con parte fuera de la pantalla.
- [x] Los menús abiertos cerca de abajo quedaban bajo la barra de tareas.

### Pedido por el usuario el 28-12-2026
Capturas 81 a 86 de `referencias/logic13-mac/`. Compilado y visto en el programa. Lo que se ha hecho está en `resumen-cambios.md`; aquí, lo que falta.

- [x] **Líneas negras y bordes arrastrables.**
- [x] **Regla de una canción muy larga:** igual que [82]. El control de zoom solo llega a 8 px por compás; para ver la canción entera, `Z`.
- [~] **Customize Control Bar and Display…** Apagado, porque aquí no hace nada: Skip Cycle, Set Punch In/Out Locator by Playhead, Software Monitoring, Pre-Fader Metering, Low Latency Monitoring Mode, Set Left/Right Locator Numerically, las casillas del LCD y el menú *Output Meter*. Los iconos de los botones nuevos son propios: no hay captura de los de Logic.
  - Nombres sin comprobar en inglés: *Skip Cycle*, *Output Meter* y *Restore* (aquí deja la barra como estaba al abrir el panel).
  - La elección es del programa, no de cada proyecto.
- [~] **Progreso al importar.** Visto: 55 minutos sacan la ventana y `katseye.mp3` no. Textos sin comprobar en inglés: *Importing large audio file.* y *Converting…*. En Logic la barra del LCD sale también mientras trabaja por detrás; aquí, solo al importar.
- [~] **Arrastrar instrumentos.** Solo se crea la pista al soltar bajo la última. Texto sin comprobar en inglés: *Drag here to create a new track.* Sin ver en Logic, y por eso sin hacer: soltar sobre una pista que ya existe o en el Mixer, y arrastrar efectos.
- [ ] **LCD con dos cifras más** [84]: con sitio, *Beats & Project* enseña también división y tic, y el compás y la tonalidad por separado. Ver de qué depende.

### Sin explicar
- [ ] Con unas ocho pistas más de Serum 2 (6,8 GB de memoria) la fluidez bajó a 100–130 fps, pero esa medida se hizo mientras se usaba el programa. En una copia limpia del proyecto: 144 fps. Repetirla sin tocar nada.
- [x] **Cierre al salir.** Había dos causas, las dos arregladas: cerrar mientras el proyecto cargaba (5 de 5 bien) y haber abierto el menú de Track Alternatives (una caída vista; después, salida limpia con el mismo paso). El de `libwinpthread` no se ha vuelto a ver; puede ser lo mismo, sin demostrar.

## 2. Por comprobar

### Correcciones compiladas que nadie ha vuelto a mirar
- [ ] Punto de automatización: moverlo en vertical recta.
- [ ] Tramo entre dos puntos: que arrastrarlo mueva la línea.
- [ ] Tomas tras un cierre inesperado: que reaparezca la carpeta y se dibujen las notas.
- [ ] Grabar encima: que el Piano Roll pase a lo recién grabado y la lista Event no muestre regiones tapadas.
- [ ] Smart Controls: que no pida un plug-in cuando ya hay uno.
- [ ] Nombres de las regiones grabadas, que salían como `Take6_Inst 1-4.1`.
- [ ] Teclas heredadas de Ardour (`0`, `9`, `1`, `2`, `8`, `J`): que hagan lo de Logic.
- [ ] Aviso de recuperar tras un cierre inesperado, con ventana de Logic.
- [ ] Smart Tempo: que no salga la ventana en blanco y que una región en silencio no tenga tempo.
- [ ] Cabecera de pista: que diga `Trim` y no `Latch`.
- [ ] Pincel y Step Sequencer: que no se salten celdas al arrastrar rápido.
- [ ] MusicXML y Final Cut: que las pistas salgan en su orden.
- [ ] Nombres de las categorías de Audio FX.

### Mixer, envíos y bounce
- [ ] Los otros siete filtros. Bus e Input no filtran nada: el motor no tiene esos canales.
- [ ] Copy Pan to Send, Paste Sends Only y Remove All Sends.
- [ ] Menú de Group y Group Settings.
- [ ] Vistas Single y All, y las órdenes de selección de Edit.
- [ ] Bounce in Place: Selected Track, One File per Region, Normalize, cola de audio, Bypass Effect Plug-ins y Second Loop Pass.

### Menús
- [ ] Órdenes de Edit: Select, Select Tracks, Repeat, Split, Move, Trim, Convert, Time Stretch, Delete MIDI Events, Cut/Insert Time.
- [ ] Track (ordenar, ocultar y mostrar pistas), Navigate y Mix.
- [ ] Piano Roll: Select (misma nota, más aguda, más grave…) y Set MIDI Channel to Voice Number.
- [ ] Count-in con otros valores (2 a 6 compases y fracciones).
- [ ] Smart Tempo: Apply Changes, x2 y Signature.

### Plug-ins
- [ ] VST: Add VST Folder…, Full Reset & Rescan, Change Instrument… y que uno colgado se salte a los 60 s.
- [ ] El resto de VST instalados: solo se escanearon.
- [ ] Reemplazar un efecto con las flechas.

### Ventanas y archivos
- [ ] Insert Time y Cut Time, Save A Copy As, Save as Template, editar marcador, Clean Up, y las ventanas de tempo, nota, comentarios y About.
- [ ] Ventana de archivos de Windows: elegir carpeta y varios archivos a la vez.
- [ ] Soltar archivos desde el Explorador de Windows.
- [ ] Importar AAF.
- [ ] Library: guardar y borrar.
- [ ] My Info, acción de arranque y panel de progreso.
- [ ] Dispositivo de audio nuevo que no arranca: que vuelva al anterior.

### Sonido y otros
- [~] **Flex con una voz real:** medido con dos voces y comparado con Logic 13, en Flex Pitch y en los seis modos de tiempo. Falta oírlo.
- [ ] Glissando del teclado del Piano Roll: se vio, no se oyó.
- [~] Varispeed: el efecto en el sonido está programado (`varispeed.cc`); falta oírlo. El Bounce ya lo aplica (0.7.0).
- [ ] Multi-timbral: canales y sonidos.
- [ ] Botón Level Overview, rebote en Browser y loops, y brillo al pulsar.

### Escrito tras los dos videos con voz del 27-12-2026
Compilado el 27-12. Detalle en `logic13-video-explicado.md`.
- [ ] Color de las regiones, cursor siempre en flecha y silencio al arrastrar el cabezal.
- [~] Flex: vistos los menús del editor de pista, encender Flex y el aviso al pasar de Pitch a Time. La ventana *Analyzing transients…* fue tan rápida que no se vio.
- [~] Pestaña File: se abre y dibuja la onda. Sin probar sus menús ni la edición.
- [x] Arrastrar un audio: región fantasma y *Create New Track using:*, que no se veía porque quedaba debajo de las cabeceras. Visto el 30-12-2026 con un loop del Browser. Quick Sampler crea la pista con Fluid Synth: falta que use el nuestro.
- [ ] Repeticiones de un loop más apagadas y con pico. Mirar que no baje la fluidez.
- [~] Browser: vistas la búsqueda con etiqueta y las categorías. Sin probar el borde arrastrable.
- [x] Sound Library, con los 16 paquetes de Logic del usuario.
- [ ] De esos paquetes, lo que usa instrumentos que aún no existen (aplazado por el usuario): 2441 patches, ajustes de Alchemy, Sampler, Quick Sampler y Sample Alchemy, 92 respuestas de Space Designer y las cuadrículas de Live Loops.
- [ ] Loops MIDI y de patrón: entran como audio; en Logic son notas con su instrumento.
- [~] Detección de Flex Pitch: el mismo semitono que Logic el 94–95 % del tiempo en una voz en seco, y el 80 % en una producida. Falta partir en más notas las oscilaciones lentas, como Logic.

## 3. Por programar

### Mixer
- [x] Automatización **Relative**, 29-12-2026. Falta grabarla con el fader.
- [x] Create New VCA, 29-12-2026.
- [ ] Undo propio del Mixer.
- [ ] Atajos `⇧A`, `⇧S`, `⇧F`, `⇧O`, `⇧E`, `⇧C`, `⇧M`, `⌃N` y `⌃T`.
- [ ] Cut en el menú Edit.
- [ ] I/O Labels, Long Faders, Notes y Configure Channel Strip Components.
- [ ] Binaural Panner.
- [ ] Include Instrument Multi-Outputs en Bounce in Place (sale apagado).

### Pistas y edición
- [x] Shuffle, Slip y Rotate de regiones, 29-12-2026.
- [~] Undo History: visto, y saltar a un paso anterior también. Sin probar Delete Undo History.
- [ ] Similar Regions en Select.
- [~] Auto Set Locators: escrito el 1-1-2027 con las regiones, sin probar. Faltan las opciones por Marquee, marcador y notas, y Alignment Guides.
- [ ] Opciones de los botones Play y Stop.
- [ ] Modos nuevos del LCD.
- [ ] Filtros por tipo en la lista Event.
- [ ] Smart Tempo con Tempo: Variable.
- [ ] Buscador en los menús.
- [x] Afinador propio, 29-12-2026. Falta el botón `M`.

### Enseñado por el usuario el 27-12-2026
Detalle en `logic13-video-usuario.md`.
- [x] **Repetir una región arrastrando la parte alta de su borde derecho**, con su etiqueta. Visto con audio.
- [~] **Free Tempo Recording:** visto el botón, el solo automático, FREE en el LCD, el diálogo y la primera opción. Sin probar las otras tres ni una interpretación real: se grabó casi silencio. Solo audio, y pone **un** tempo: no sigue las variaciones, como hace Logic.
- [x] Botón Flashback Capture en la barra. Solo MIDI. Sin el atajo `⇧R`.
- [x] **Ventana pequeña:** `»`, `…` y el Browser en iconos. Al ensanchar vuelve todo.
- [~] Menú completo de una nota en el Piano Roll: se abre completo; sus órdenes no se han probado una a una. Faltan Articulation y los recortes con hueco de 8 ticks o solape de 4.
- [~] Automation/MIDI y Collapse Mode del Piano Roll: hechos y vistos el 28-12-2026 (puntos, tramos, lápiz, velocidad, Bypass, Track, deshacer, guardar y reabrir). Sin probar: Pitch Bend, Program Change, copiar y pegar puntos, y oír los controladores. Diferencias con Logic:
  - Volume, Pan, Mute y plug-ins solo se automatizan en la pista, y los controladores MIDI solo en la región; en Logic valen en las dos.
  - Faltan Smart Controls en el menú, Solo, *Automation Curve Tool* y las barras de los controladores en las regiones de Tracks.
  - A criterio: el azul de los demás controladores, y Sustain en escalones, que es como suena.
- [x] Teclado del Piano Roll: tecla gris con punto, y sumar notas a la selección al arrastrar.
- [x] Etiqueta de las notas: pico, diferencia de posición y duración, línea vertical y fundido. Más nombres de acordes.

### Ventanas de exportar (pedido el 30-12-2026)
- [x] **Hecho el 30-12-2026, y M4A el 1-1-2027; falta CD.** Copiar de Logic 13 las ventanas de exportar, como la de exportar en WAV y las demás de ese tipo: Bounce y las de *File ▸ Export* (audio de pistas, regiones y selección, y MIDI). Mismas opciones, textos y disposición. Antes, abrirlas en Logic y anotarlas en `logic13-en-vivo.md`.

### Ventana de los plug-ins
- [x] Setting siguiente y anterior con `]` y `[`, y flechas en la cabecera. Con el foco dentro de la ventana propia del VST, la tecla puede no llegar.
- [~] Save As Default y Recall Default, escritos el 29-12-2026 y sin probar. Falta Load….
- [x] Dos filas, Side Chain, Undo y Redo propios, View (Controls y Editor), nombre grande en el pie y borde blanco, 29-12-2026.
- [ ] Sin probar: volver de Controls a Editor, el eslabón, ventanas estrechas y el sonido por Side Chain.
- [ ] Tamaño en porcentaje, de 50 a 200 %.

### Flex
Detalle y orden en `flex.md`, apartado 6.
- [~] **Fácil:** vistos los menús contextuales, las notas con el color de la pista y mover una nota. Sin probar: límites y rapidez de los seis puntos, Reset All, Slice at Flex Markers y *Don't ask again* (vale hasta cerrar el programa).
- [~] **Sonido, poco código:** Complex (R3), Grain Size, Crossfade y Decay infinito están compilados. **Hay que oírlos.**
- [x] Visto en el programa: Create MIDI Track, límites de Vibrato, cápsula, Rhythmic, Slicing, Percussive, Formants, Freeze Mode, casilla Flex, y guardar y reabrir.
- [ ] **Zoom con un audio largo:** 120–129 fps con la onda normal (con Flex a la vista, 143). El proyecto de VST, con audios cortos, da 144.
- [ ] Una pista silenciada sigue moviendo su medidor: mirar si Logic hace lo mismo.
- [x] **Vibrato como el de Logic:** multiplica todo lo que el tono se aparta del centro de la nota, y se apaga a unos 100 ms de la nota pegada. 6 cents de diferencia mediana con una voz real.
- [~] **Sonido:** uniones suaves, consonantes, Percussive, Rhythmic con colas y Slicing por transitorios. Medido; **falta oírlo**.
- [~] Formants, Freeze Mode, casilla Flex de la región, pista MIDI desde Flex Pitch y cápsula del marcador.
- [ ] **Smart Tempo de la región** (antes Flex & Follow), File Tempo, Is a Loop y Speed. Pide regiones más largas que su archivo.
- [~] Botón **Freeze** en la cabecera, con Freeze Mode. Visto congelar y descongelar en Pre Fader; falta Source Only.
- [ ] *Analyze Audio for Flex Editing* en Edit.
- [ ] Caja fantasma al arrastrar Formant Shift.
- [ ] Detectar notas por debajo de 65 Hz y por encima de 1050 Hz.

### Animaciones
- [ ] Fundido de la etiqueta de ayuda al soltar (~270 ms) y espera de ~200 ms al cambiar de submenú. No se han encontrado en el código.

### Línea de tiempo (pedido el 28-12-2026)
Medido en Logic; detalle en `timeline-logic.md`.
- [~] **Cabezal pegado a la rejilla.** Visto en Tracks, con Smart y con Snap apagado. Falta probar el Piano Roll y `Control+Shift`.
- [ ] Lo que falta mirar en Logic: ciclo, recortar, cortar y repetir.
- [x] **Poner hi-hats en el área de pistas** (lo que en FL Studio es la *Playlist*). Los sonidos y las regiones solo caían en los tiempos; ahora, en el paso de Logic según el zoom. Compilado y visto.

### ARA (pedido el 28-12-2026)
Compilado y probado con el plug-in de prueba de Celemony. Detalle en `ara.md`.
- [ ] Probarlo con Melodyne (lo hará el usuario cuando lo tenga), y mirar tempo, ciclo y la ventana del plug-in.
- [ ] Comprobar en Logic cómo se llama y dónde sale en el menú; aquí es una segunda entrada, `Nombre (ARA)`.
- [ ] Lo que falta, en `ara.md`: fundidos cruzados, Flex y efectos de región.

### Proyectos de Logic (`.logicx`)
Detalle en `plan-logicx.md` y `formato-logicx.md`.
- [x] Mixer, automatización del canal, notas, audio y Flex, en los dos sentidos. COFFEE The Pun, con sus ajustes.
- [x] Tomas, comps, alternativas y crossfades, 30 y 31-12-2026.
- [~] Automatización de plug-ins: controles (30-12-2026) y encendido y apagado (31-12-2026). Falta abrirla en Logic y el Mute de un envío.
- [ ] Conservar lo que OpenLogic no entiende.
- [ ] Por comprobar: abrir en Logic las fichas de plug-in de la última versión compilada (se vieron con un archivo corregido a mano), los controles del LA-2A y The God Particle en un Mac.

- [ ] Pedido el 31-12-2026: importar mejor los originales, sobre todo el Flex, y guardar siempre en `.logicx` como lo hace Logic. Con el resto de lo pedido ese día, en `resumen-cambios.md`, apartado 3.

### Instalador y actualizaciones (hecho el 29-12-2026)
- [x] Instalador, versión propia (0.6.0), logo nuevo y actualizaciones firmadas. Detalle en `ardour-cambios.md`. Probado: instalar, actualizar de 0.6.0 a 0.6.1, archivo alterado o cortado, casilla apagada, doble clic en un proyecto y desinstalar.
- [x] Publicada la 0.6.0 el 29-12-2026, en GitHub y en la web, con todo lo hecho hasta ese día.
- [x] **Hecho el 30-12-2026, en la 0.7.0:** que no salga nunca el cartel *Welcome to OpenLogic*, el asistente de Ardour que aparece la primera vez que se abre (`new_user_wizard.cc` y `startup_fsm.cc`). Pedido el 29-12-2026.
- [ ] `PBD::equivalent_paths` (de Ardour) da por iguales todos los archivos del mismo disco en Windows. Por eso el programa cree que cualquier archivo del disco está dentro del proyecto (`path_is_within`). Falta arreglarlo y ver qué cambia.

## 4. Orden de trabajo
El de `resumen-cambios.md`:
1. ~~Record~~: hecho el 29-12-2026.
2. ~~Multi-Output~~: sin prioridad.
3. ~~Flex comparado con Logic en voces reales~~: hecho el 29-12-2026; falta oírlo.
4. `.logicx`: conservar lo que no se entiende. Tomas, crossfades y automatización de plug-ins, hechos.
5. ~~Quitar *Welcome to OpenLogic*~~: hecho el 30-12-2026.
6. Repasar lo corregido sin volver a mirar.
7. El resto de comprobaciones, entre ellas Free Tempo con una interpretación de verdad, y lo que falta por programar.
8. **Comprobación completa del programa** (abajo).

### Comprobación completa, al final
- [ ] Pedida por el usuario el 30-12-2026. La hace Claude, **solo cuando el usuario diga que es el momento**; hasta entonces, recordársela como pendiente. Abarca todo el programa: todas las opciones y todos los ajustes, entre ellos menús, ventanas, Settings y Project Settings.

~~El instalador~~: hecho y publicado el 29-12-2026.
