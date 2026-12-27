# Pendientes de OpenLogic

Al 27-12-2026. Todo lo que queda por arreglar, comprobar o programar, reunido de `fallos.md`, `logic13-en-vivo.md`, `logic13-plugins.md`, `flex.md`, `logic13-video-usuario.md` y `ardour-cambios.md`. Al terminar algo, se marca aquí y el detalle se anota en su documento.

- **Por arreglar:** falla, visto en el programa.
- **Por comprobar:** ya está programado y compilado, pero nadie lo ha visto funcionar.
- **Por programar:** no existe todavía.

## 1. Por arreglar

### Urgente
- [ ] **COFFEEPUN deja la pista muda al abrir un proyecto.** Suena si se apaga y se enciende. Mientras está mudo, un bounce también sale en silencio. Visto dos veces en Inst 3 de una copia de `Prueba VST`. Causa sin averiguar. Mirar también si les pasa a otros plug-ins, empezando por LA-2A.

### Normal
- [ ] **Separate MIDI Events se queda unos 5 s parado con Serum 2**, porque carga un instrumento por cada altura. Mínimo, mostrar el panel de progreso.
- [ ] **Undo tras Separate MIDI Events no quita las pistas creadas** (por el código: solo se deshacen las regiones).
- [ ] **OTT.dll, Serum.dll, Xpand!2.dll, dblue_Crusher.dll y dblue_TapeStop.dll no cargan** en el escáner. Son VST2, probablemente de 32 bits. Serum y OTT tienen versión VST3, que sí carga.
- [ ] **Los submenús `More` siguen con órdenes de Ardour.** Algunas funciones solo están ahí: darles su sitio y borrar el submenú.
- [ ] **`Open Movie` depende de un programa externo**, el servidor de vídeo de Ardour.

### Enseñado por el usuario el 27-12-2026
Detalle en `logic13-video-usuario.md`.
- [ ] **Al grabar audio, la región va hasta 2,8 s por detrás del cabezal** y avanza a saltos de 2,7 s. En Logic crece pegada a él. Causa vista en el código: `AudioStreamView::update_rec_regions`.
- [ ] Al parar de grabar sale medio segundo el nombre `Take2_Audio 1-1.1`.
- [ ] Clic derecho bajo las cabeceras: abre Create New Track en vez del menú de Logic.

### Sin explicar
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
- [ ] Finder: elegir carpeta y varios archivos a la vez.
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
- [ ] Undo History.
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
- [ ] **Repetir una región arrastrando la parte alta de su borde derecho**, con su cursor y su etiqueta.
- [ ] **Free Tempo Recording:** botón, solo automático, FREE en el LCD y diálogo al parar.
- [ ] Botón Flashback Capture en la barra.
- [ ] **Ventana pequeña:** pasar a `»` y `…` lo que no cabe, y dejar el Browser en iconos.
- [ ] Menú completo de una nota en el Piano Roll.
- [ ] Teclado del Piano Roll: tecla gris con punto, y sumar notas a la selección al arrastrar.
- [ ] Etiqueta de las notas: pico, diferencia de posición y duración, línea vertical y fundido. Más nombres de acordes.

### Ventana de los plug-ins
- [ ] Setting siguiente y anterior con `]` y `[`.
- [ ] Load…, Save As Default y Recall Default.
- [ ] Deshacer y rehacer propios.
- [ ] Tamaño en porcentaje, de 50 a 200 %.

### Flex
Detalle y orden en `flex.md`, apartado 6.
- [ ] **Fácil:** límites y rapidez de los seis puntos de la nota (Gain ±30, Pitch Drift sin tope, Formant Shift más lento), menús contextuales (Set to Perfect Pitch, Reset All Flex Edits…), casilla *Don't ask again*, y notas con el color de la pista.
- [ ] **Sonido, poco código:** Complex en Polyphonic con el motor R3 de RubberBand, Grain Size y Crossfade en Tempophone, Decay infinito en Slicing.
- [ ] **Sonido de la voz:** Vibrato que no borre el portamento, uniones suaves entre notas ligadas, consonantes sin zumbido y Percussive.
- [ ] **Rhythmic** repitiendo la cola de cada golpe.
- [ ] Formant Track y Formants Process, guardar Freeze Mode, Flex & Follow, y Create MIDI Track from Flex Pitch Data.
- [ ] Cápsula con lo que se ha movido un marcador.

## 4. Orden recomendado
1. COFFEEPUN mudo al abrir.
2. Las correcciones compiladas sin mirar: es rápido y puede destapar fallos.
3. Mixer, menús y bounce sin comprobar.
4. Flex con una voz real, y luego lo fácil de Flex.
5. Lo que falta por programar.

No se incluyen las fases de `plan-openlogic.md`: es del 25-12-2026 y buena parte ya está hecha, así que habría que contrastarla antes de usarla.
