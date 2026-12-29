# Pendientes de OpenLogic

Al 28-12-2026. Detalle de lo que queda por arreglar, comprobar o programar. **El estado general y el orden de trabajo están en `resumen-cambios.md`, que manda si algo no coincide.** Reunido de `fallos.md`, `logic13-en-vivo.md`, `logic13-plugins.md`, `flex.md`, `logic13-video-usuario.md`, `logic13-video-explicado.md` y `ardour-cambios.md`. Al terminar algo, se marca aquí y el detalle se anota en su documento.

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
- [x] **Undo tras Separate MIDI Events** quita también las pistas creadas, y Redo las vuelve a crear. Visto con cuatro Serum 2: deshacer tarda 3–4 s, porque los descarga.
- [x] **OTT.dll, Serum.dll, Xpand!2.dll, dblue_Crusher.dll y dblue_TapeStop.dll.** Los detecta solos. Vistos en el programa: Xpand!2 suena, también al reabrir; por dblue Crusher y TapeStop pasa el sonido; OTT mueve sus medidores; Serum abre y pide su número de serie. De OTT y Serum se usa la versión de 64 bits.
- [~] **Submenús `More`** borrados, con lo útil en su sitio de Logic. Vistos: Freeze (Pre Fader), Track Alternatives (New y cambiar entre dos) y arrastrar pistas dentro y fuera de un Track Stack. Sin ejecutar una a una: Freeze en Source Only, Remove Fades, Lock SMPTE Position, Search and Select Track, Create Marker for Region Selection. Queda de Ardour el menú contextual de una selección de rango. En Track Alternatives faltan Show Inactive y Delete Inactive.
- [~] **`Open Movie`** sin programa externo. Visto: abrir, pista con miniaturas, ventana que sigue al cabezal, Import Audio from Movie, Remove Movie y reabrir el proyecto. Faltan Export Audio to Movie y sacar la película del proyecto.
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
- [~] **Customize Control Bar and Display…** Apagado, porque aquí no hace nada: Skip Cycle, Set Punch In/Out Locator by Playhead, Software Monitoring, Pre-Fader Metering, Low Latency Monitoring Mode, Set Left/Right Locator Numerically, Tuner, las casillas del LCD y el menú *Output Meter*. Los iconos de los botones nuevos son propios: no hay captura de los de Logic.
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
- [x] Sound Library, con los 16 paquetes de Logic del usuario.
- [ ] De esos paquetes, lo que usa instrumentos que aún no existen (aplazado por el usuario): 2441 patches, ajustes de Alchemy, Sampler, Quick Sampler y Sample Alchemy, 92 respuestas de Space Designer y las cuadrículas de Live Loops.
- [ ] Loops MIDI y de patrón: entran como audio; en Logic son notas con su instrumento.
- [ ] Detección de Flex Pitch, ajustada con `Audio 1.wav` contra Logic: verla en el programa y con otras voces.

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
- [ ] Auto Set Locators y Alignment Guides.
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

### Ventana de los plug-ins
- [x] Setting siguiente y anterior con `]` y `[`, y flechas en la cabecera. Con el foco dentro de la ventana propia del VST, la tecla puede no llegar.
- [~] Save As Default y Recall Default, escritos el 29-12-2026 y sin probar. Falta Load….
- [ ] Deshacer y rehacer propios.
- [ ] Tamaño en porcentaje, de 50 a 200 %.

### Flex
Detalle y orden en `flex.md`, apartado 6.
- [~] **Fácil:** vistos los menús contextuales, las notas con el color de la pista y mover una nota. Sin probar: límites y rapidez de los seis puntos, Reset All, Slice at Flex Markers y *Don't ask again* (vale hasta cerrar el programa).
- [~] **Sonido, poco código:** Complex (R3), Grain Size, Crossfade y Decay infinito están compilados. **Hay que oírlos**, mejor con una voz real.
- [x] Visto en el programa: Create MIDI Track, límites de Vibrato, cápsula, Rhythmic, Slicing, Percussive, Formants, Freeze Mode, casilla Flex, y guardar y reabrir.
- [ ] **Zoom con un audio largo:** 120–129 fps con la onda normal (con Flex a la vista, 143). El proyecto de VST, con audios cortos, da 144.
- [ ] Una pista silenciada sigue moviendo su medidor: mirar si Logic hace lo mismo.
- [ ] **Vibrato distinto del de Logic,** medido con una voz al 200 %: Logic amplía toda la desviación respecto al centro, suavizada (unos 60 ms), con unos 10 ms de retraso y apagándose hacia los bordes de la nota; aquí solo cambia donde hay una onda clara. Esa fórmula explica un 39 % de lo que hace Logic: faltan los tres puntos sin descifrar de cada nota (`logicx-campos.md`).
- [~] **Sonido:** Vibrato sin tocar el portamento, uniones suaves, consonantes, Percussive, Rhythmic con colas y Slicing por transitorios. Medido; **falta oírlo**.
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
- [ ] Probarlo con Melodyne, y mirar tempo, ciclo y la ventana del plug-in.
- [ ] Comprobar en Logic cómo se llama y dónde sale en el menú; aquí es una segunda entrada, `Nombre (ARA)`.
- [ ] Lo que falta, en `ara.md`: fundidos cruzados, Flex y efectos de región.

### Instalador (para el final, pedido el 28-12-2026)
- [ ] Un instalador clásico de Windows: se instala en `Archivos de programa`, con accesos directos en el menú Inicio y el escritorio, y desinstalador en «Aplicaciones instaladas». El usuario pidió dejarlo para el final.
  - `makensis.exe` (NSIS) ya está en `D:\msys64\ucrt64\bin`; Inno Setup no está instalado, pero está en winget.
  - Se empaqueta la carpeta `OpenLogic` que arma `reunir.py` (317 MB, 1399 archivos), compilada con `compilar.ps1 -Publico` para no llevar el icono de `.local`.
  - La configuración y la caché van a la carpeta del usuario, no a la del programa. Falta probarlo instalado en `Archivos de programa`, sin permisos de administrador.
  - Por decidir: abrir los proyectos `.ardour` con doble clic. Al terminarlo, cambiar también las instrucciones del README y la página de descarga.

## 4. Orden de trabajo
El de `resumen-cambios.md`:
1. ~~Record~~: hecho el 29-12-2026.
2. ~~Multi-Output~~: sin prioridad.
3. Oír Flex con una voz real, y Free Tempo con una interpretación de verdad.
4. Repasar lo corregido sin volver a mirar.
5. El resto de comprobaciones y lo que falta por programar.
6. Al final de todo, el instalador.
