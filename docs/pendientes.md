# Pendientes de OpenLogic

Al 27-12-2026. Todo lo que queda por arreglar, comprobar o programar, reunido de `fallos.md`, `logic13-en-vivo.md`, `logic13-plugins.md`, `flex.md`, `logic13-video-usuario.md`, `logic13-video-explicado.md` y `ardour-cambios.md`. Al terminar algo, se marca aquí y el detalle se anota en su documento.

- **Por arreglar:** falla, visto en el programa.
- **Por comprobar:** ya está programado y compilado, pero nadie lo ha visto funcionar.
- **Por programar:** no existe todavía.
- **[x] Hecho:** compilado y visto funcionar el 27-12-2026 en una copia de `Prueba VST`.
- **[~] A medias:** compilado y visto en parte; se dice qué falta por ver.

## 1. Por arreglar

### Urgente
- [x] **COFFEEPUN dejaba la pista muda al abrir un proyecto.** Ahora suena al abrir, sin apagarlo y encenderlo. Se perdía la petición de reinicio del plug-in mientras cargaba su estado (`vst3_plugin.cc`). Sin mirar aparte: un Bounce recién abierto.

### Normal
- [x] **Separate MIDI Events** muestra su progreso. Además separa todas las regiones elegidas (antes, solo la primera) y el menú ya no queda dibujado detrás. Sigue cargando un instrumento por altura y región: con dos regiones salen ocho pistas, sin compartirlas.
- [ ] **Undo tras Separate MIDI Events no quita las pistas creadas** (por el código: solo se deshacen las regiones). No se ha tocado: en Ardour crear pistas no se puede deshacer.
- [ ] **OTT.dll, Serum.dll, Xpand!2.dll, dblue_Crusher.dll y dblue_TapeStop.dll no cargan** en el escáner. Son VST2, probablemente de 32 bits. Serum y OTT tienen versión VST3, que sí carga.
- [ ] **Los submenús `More` siguen con órdenes de Ardour.** Algunas funciones solo están ahí: darles su sitio y borrar el submenú.
- [ ] **`Open Movie` depende de un programa externo**, el servidor de vídeo de Ardour.

### Enseñado por el usuario el 27-12-2026
Detalle en `logic13-video-usuario.md`.
- [x] **La región grabada va pegada al cabezal**, también encima de otra región, donde quedaba tapada.
- [x] Al parar de grabar sale directamente el nombre final.
- [x] Clic derecho bajo las cabeceras: menú de Logic. Faltan New Session Player y los tres de valores de usuario.

### Encontrado y arreglado al probar (27-12-2026)
- [x] Las notas graves no se dibujaban en Tracks si otra región de la pista usaba otras alturas.
- [x] La ventana de un plug-in se abría con parte fuera de la pantalla.
- [x] Los menús abiertos cerca de abajo quedaban bajo la barra de tareas.

### Sin explicar
- [ ] Con unas ocho pistas más de Serum 2 (6,8 GB de memoria) la fluidez bajó a 100–130 fps, pero esa medida se hizo mientras se usaba el programa. En una copia limpia del proyecto: 144 fps. Repetirla sin tocar nada.
- [ ] Un cierre dentro de `libwinpthread` al salir, visto una vez.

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
- [ ] **Flex con una voz real.** También Slicing, Rhythmic, Polyphonic, Speed y Tempophone.
- [ ] Glissando del teclado del Piano Roll: se vio, no se oyó.
- [ ] Varispeed: el efecto en el sonido.
- [ ] Multi-timbral: canales y sonidos.
- [ ] Botón Level Overview, rebote en Browser y loops, y brillo al pulsar.

### Escrito tras los dos videos con voz del 27-12-2026
Compilado el 27-12. Detalle en `logic13-video-explicado.md`.
- [ ] Color de las regiones, cursor siempre en flecha y silencio al arrastrar el cabezal.
- [~] Flex: vistos los menús del editor de pista, encender Flex y el aviso al pasar de Pitch a Time. La ventana *Analyzing transients…* fue tan rápida que no se vio.
- [~] Pestaña File: se abre y dibuja la onda. Sin probar sus menús ni la edición.
- [ ] Arrastrar un audio: *Create New Track using:* y región fantasma.
- [ ] Repeticiones de un loop más apagadas y con pico. Mirar que no baje la fluidez.
- [~] Browser: vistas la búsqueda con etiqueta y las categorías. Sin probar el borde arrastrable.
- [~] Sound Library: la ventana se abre, vacía. Falta añadir la carpeta `Samples` del usuario.
- [ ] Detección de Flex Pitch, ajustada con `Audio 1.wav` contra Logic: verla en el programa y con otras voces.

## 3. Por programar

### Mixer
- [ ] Automatización **Relative**. Necesita una segunda curva en el motor.
- [ ] Create New VCA.
- [ ] Undo propio del Mixer.
- [ ] Atajos `⇧A`, `⇧S`, `⇧F`, `⇧O`, `⇧E`, `⇧C`, `⇧M`, `⌃N` y `⌃T`.
- [ ] Cut en el menú Edit.
- [ ] I/O Labels, Long Faders, Notes y Configure Channel Strip Components.
- [ ] Binaural Panner.
- [ ] Include Instrument Multi-Outputs en Bounce in Place (sale apagado).

### Pistas y edición
- [ ] Shuffle, Slip y Rotate.
- [~] Undo History: visto, y saltar a un paso anterior también. Sin probar Delete Undo History.
- [ ] Similar Regions en Select.
- [ ] Auto Set Locators y Alignment Guides.
- [ ] Opciones de los botones Play y Stop.
- [ ] Modos nuevos del LCD.
- [ ] Filtros por tipo en la lista Event.
- [ ] Smart Tempo con Tempo: Variable.
- [ ] Buscador en los menús.
- [ ] Afinador propio. El de Ardour se quitó.

### Enseñado por el usuario el 27-12-2026
Detalle en `logic13-video-usuario.md`.
- [x] **Repetir una región arrastrando la parte alta de su borde derecho**, con su etiqueta. Visto con audio.
- [~] **Free Tempo Recording:** visto el botón, el solo automático, FREE en el LCD, el diálogo y la primera opción. Sin probar las otras tres ni una interpretación real: se grabó casi silencio. Solo audio, y pone **un** tempo: no sigue las variaciones, como hace Logic.
- [x] Botón Flashback Capture en la barra. Solo MIDI. Sin el atajo `⇧R`.
- [x] **Ventana pequeña:** `»`, `…` y el Browser en iconos. Al ensanchar vuelve todo.
- [~] Menú completo de una nota en el Piano Roll: se abre completo; sus órdenes no se han probado una a una. Faltan Articulation y los recortes con hueco de 8 ticks o solape de 4.
- [x] Teclado del Piano Roll: tecla gris con punto, y sumar notas a la selección al arrastrar.
- [x] Etiqueta de las notas: pico, diferencia de posición y duración, línea vertical y fundido. Más nombres de acordes.

### Ventana de los plug-ins
- [x] Setting siguiente y anterior con `]` y `[`, y flechas en la cabecera. Con el foco dentro de la ventana propia del VST, la tecla puede no llegar.
- [ ] Load…, Save As Default y Recall Default.
- [ ] Deshacer y rehacer propios.
- [ ] Tamaño en porcentaje, de 50 a 200 %.

### Flex
Detalle y orden en `flex.md`, apartado 6.
- [~] **Fácil:** vistos los menús contextuales, las notas con el color de la pista y mover una nota. Sin probar: límites y rapidez de los seis puntos, Reset All, Slice at Flex Markers y *Don't ask again* (vale hasta cerrar el programa).
- [~] **Sonido, poco código:** Complex (R3), Grain Size, Crossfade y Decay infinito están compilados. **Hay que oírlos**, mejor con una voz real.
- [x] Visto en el programa: Create MIDI Track, límites de Vibrato, cápsula, Rhythmic, Slicing, Percussive, Formants, Freeze Mode, casilla Flex, y guardar y reabrir.
- [ ] **Zoom con un audio largo:** 120–129 fps con la onda normal (con Flex a la vista, 143). El proyecto de VST, con audios cortos, da 144.
- [ ] Una pista silenciada sigue moviendo su medidor: mirar si Logic hace lo mismo.
- [~] **Sonido:** Vibrato sin tocar el portamento, uniones suaves, consonantes, Percussive, Rhythmic con colas y Slicing por transitorios. Medido; **falta oírlo**.
- [~] Formants, Freeze Mode, casilla Flex de la región, pista MIDI desde Flex Pitch y cápsula del marcador.
- [ ] **Smart Tempo de la región** (antes Flex & Follow), File Tempo, Is a Loop y Speed. Pide regiones más largas que su archivo.
- [ ] Botón **Freeze** en la cabecera, que use Freeze Mode.
- [ ] *Analyze Audio for Flex Editing* en Edit.

## 4. Orden recomendado
1. Oír Flex con una voz real, y Free Tempo con una interpretación de verdad.
2. Las correcciones compiladas sin mirar: es rápido y puede destapar fallos.
3. Mixer, menús y bounce sin comprobar.
4. Lo que falta por programar.

No se incluyen las fases de `plan-openlogic.md`: es del 25-12-2026 y buena parte ya está hecha, así que habría que contrastarla antes de usarla.
