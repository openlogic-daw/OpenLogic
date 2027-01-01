# Cambios recientes, correcciones y pendientes

Estado al 1-1-2027. **Es el documento de estado: si otro lo contradice, manda este.** El detalle de cada pendiente está en `pendientes.md`.

## Versión publicada: 0.8.3 alpha (1-1-2027)
En [GitHub](https://github.com/openlogic-daw/OpenLogic/releases/tag/v0.8.3-alpha), con `main`. La página web sigue en la 0.7.0. Instalador firmado y `.zip`, con los 43 efectos y los 15 instrumentos, todos ya con Bypass (los instrumentos, recompilados). Comprobado que arranca; el instalador, sin probar.

Compilado y probado en el programa, salvo lo que se dice.
- **Ventana gris de un plug-in al volver de minimizar:** corregido. GDK marcaba como retirada la ventana de dentro al ocultarse la principal (`libs/tk/ydk/gdkwindow.c`, `set_viewable`). Visto con Serum 2. La ventana queda enlazada a la principal también si no se abre desde el Mixer.
- **Importar proyectos de Logic, mucho más rápido.** El de 42 pistas, de más de un minuto a unos 8,5 s; *Street Lights*, unos 7. Tres causas: los menús MIDNAM de Ardour, que no se ven, se rehacían en todas las pistas por cada sampler (`midi_time_axis.cc`); el orden de los canales y la latencia se recalculaban por cada plug-in (`ardour/graph_hold.h`); y los sonidos del sampler usaban el conversor lento. Comprobado: mismos procesadores, valores y regiones; *Street Lights* suena igual a 0,1 dB y sin desafinar. Con `OPENLOGIC_MEASURE`, los tiempos de cada fase salen por stderr.
- **Cuadrícula de las pistas y regla** medidas en capturas de Logic 13: fondo `#141414` (`#1b1b1b` la pista elegida), líneas blancas al 14, 10, 7 y 4 % según sean número, mitad, tiempo o división. Números cada 1, 2, 4, 16 o 64 compases y `3 3` a medio compás. A criterio: desde qué zoom se ven los tiempos dentro de las pistas (50 px).
- **Marcadores en la regla** si las pistas globales están cerradas, cada uno con su color y la esquina cortada. Doble clic en el nombre, renombrar; `Alt`+clic, ir a él; clic derecho, su menú. Los seis primeros colores están medidos; los siguientes, a criterio. Doble clic, `Alt`+clic y su menú, sin probar.
- **Clic derecho en la regla:** el menú de Logic entero. Nuevos: Skip Cycle (`=`, que deja de ser zoom), Set Locators by Selection (`Ctrl+U`), Auto Set Locators, Copy / Insert / Delete Section y Copy Cycle to Live Loops Scene. Probados Skip Cycle, copiar, cortar, insertar y deshacer; sin probar, Auto Set Locators y la escena. Copiar e insertar una sección no lleva la automatización ni los cambios de tempo.
- **Bounce** con la ventana de Logic 13. M4A (AAC, con el codificador de Windows, hasta 192 kbps), Split en dos archivos y el tempo escrito en el WAVE. FLAC sale de Bounce, como en Logic; sigue en Export. Apagado: CD, surround, Apple Music y 2nd Cycle Pass.
- **El MP3 salía a 63 kbps** aunque se pedían 320. Corregido, también en Export.
- **Guardar** con la ventana de Logic 13 (`logic_save.cc`): columnas, carpetas a la izquierda, Package o Folder. Sin Tags: Windows no tiene. La primera vez se elige también el sitio; si es otro, lo provisional va a la papelera. *Folder* es una carpeta con el `.logicx` dentro; el audio sigue dentro del paquete.
- **About OpenLogic** como la de Logic, con la licencia y los agradecimientos aparte.
- **Tema de Logic 11:** el mismo Browser del 13, a la izquierda y con los grises del 11. La Library queda en *View*.
- `plugin_show_window` en el servidor MCP: abre y cierra la ventana de un plug-in.

## Versión anterior: 0.6.0 alpha (29-12-2026)
- En [GitHub](https://github.com/openlogic-daw/OpenLogic/releases/tag/v0.6.0-alpha), con todo lo hecho hasta ese día. La publicó el usuario.
- **Instalador propio:** `OpenLogic-Setup.exe`, con su firma (`.sig`), y un `.zip` que no necesita instalarse.
- **Se actualiza sola** desde la 0.6.0, y solo acepta versiones firmadas. Quien tenga la 0.5 o una anterior la instala a mano.
- Logo nuevo, versión propia y proyectos `.ardour` que se abren con doble clic. Detalle en `ardour-cambios.md`.
- Corregido en ella: Flex Pitch cerraba el programa con una voz sin editar.
- **Para la siguiente:** quitar el cartel *Welcome to OpenLogic*.
- **Lleva dentro del `.exe` el icono de Logic Pro.** Corregido el 30-12-2026 para la siguiente; la publicada sigue así.

## Versión anterior: 0.7.0 alpha (31-12-2026)
En [GitHub](https://github.com/openlogic-daw/OpenLogic/releases/tag/v0.7.0-alpha), con `main`. La página web, también en la 0.7.0. Probado con dos proyectos reales, de 34 y 42 pistas.
- **Importar un proyecto de Logic abre un proyecto propio**, con su nombre, tempo, tonalidad y Varispeed. Antes se mezclaba con el que estaba abierto y conservaba el tempo de aquel: de ahí las repeticiones mal cortadas y fuera de sitio. Solo entra en el proyecto abierto si está vacío.
- **Los plug-ins de Logic suenan con los nuestros, con sus ajustes** (`logic_stock.cc`): Compressor AU = Compressor VST3, Retro Synth AU = Retro Synth VST3, etc. Solo los de Logic, y solo por los que vienen con OpenLogic (identificador `4F4C…`): uno de otra marca con el mismo nombre no cuenta. Al exportar vuelven con sus ajustes.
- **Afinación, tempo y Varispeed, comparados con el audio de Logic** (31-12-2026). Había tres fallos: no se leía la corrección de cada nota de Flex Pitch (notas a un semitono o más); el Varispeed se convertía en un tempo de 111,8 solo para el audio, y ahora se queda en 108,5 con el Varispeed encendido, como en Logic; y los deslizamientos entre notas se aplanaban. De unas 360 notas, las que se van más de 15 cents pasan de unas 105 a 5. El LCD pequeño enseña el tempo sin decimales y en naranja con Varispeed; Replace, Varispeed, Tuner y Solo se ven de partida.
- **Sampler:** proyectos guardados con sus sonidos en un solo archivo (antes, mudos), capas por fuerza, bucles y sin recortar lo que pasa de 0 dB.
- **43 efectos y 15 instrumentos propios vienen con el programa** (`lib/ardour9/vst3`). **Edowave SST-282** va igual que en el PC del usuario, con su nombre, su panel y las tablas del aparato (decidido por él el 31-12-2026).
- **Bounce y Export como en Logic:** varios destinos a la vez, Include Audio Tail, Add to Project, espacio y duración; Range, Pattern y Track as Audio File; regiones a la vez; MIDI de la selección o de todas las pistas. El Varispeed ya se oye en lo exportado.
- Fuera el cartel *Welcome to OpenLogic*. El `.exe` lleva el logo nuevo.
- **Falta:** Pedalboard, Amp, Bass Amp, Space Designer, ChromaVerb, Phat FX, Exciter, Pitch Correction, Pitch Shifter y SilverVerb siguen en gris. De ES2 y E-Piano solo se leen parte de los ajustes (de ES2, no las ondas ni casi toda la matriz). Import Project Settings, Print y Share, sin hacer. Falta que el usuario lo oiga.

## 1. Cambios recientes

### Audio
- ASIO es la salida de partida; sin ningún ASIO instalado, WASAPI. MME deja de ser el de partida en una instalación nueva, pero se puede elegir en Settings, igual que DirectSound.
- Si el dispositivo no abre al arrancar, sale Settings ▸ Audio. Al cerrarlo se reintenta y, si vuelve a fallar, se prueba WASAPI.
- El panel del controlador y la latencia están en Settings.

### Plug-ins
- Los VST2 de 32 bits funcionan, cada uno en su propio proceso. Vistos: Xpand!2, dblue Crusher y dblue TapeStop.
- Settings anterior y siguiente con `[` y `]`, y flechas en la cabecera de la ventana.
- Plug-in Manager.

### Flex
- **Flex Pitch:** Vibrato sin tocar el portamento, Formants y Create MIDI Track.
- **Flex Time:** Rhythmic con colas, Slicing por transitorios y Percussive.
- Freeze Mode y casilla Flex de la región.

### Pistas y edición
- Freeze y Track Alternatives en el menú de pista.
- Repetir una región arrastrando la parte alta de su borde derecho.
- Free Tempo Recording, Flashback Capture (solo MIDI) y Undo History.
- Audio arrastrado a las pistas y pestaña File.
- Piano Roll: menú completo de una nota, etiquetas y teclado como en Logic.

### Mixer, ventanas y archivos
- Envíos y buses, Library, Settings y Key Commands.
- Browser nuevo y Sound Library.
- `Open Movie` sin programas externos: pista con miniaturas y ventana que sigue al cabezal.
- Ventana de archivos de Windows en lugar del Finder de WacOS.
- Aspecto Logic 11 y adaptación a ventanas pequeñas.

**De lo anterior, no consta que se haya probado:** audio arrastrado a las pistas, menús y edición de la pestaña File, cada orden del menú de una nota y Delete Undo History.

### Limpieza
- Fuera el servidor de vídeo, los submenús `More` y las ventanas de Ardour ya sustituidas.
- README en inglés, con logo y capturas nuevas.
- Los paquetes de Windows se distribuyen bajo GPL v3, por el SDK de ASIO.

### 28-12-2026 (compilado y visto en el programa con *Prueba VST*)
- **Importar audio es casi inmediato.** `katseye.mp3` (2:12, 44,1 kHz en un proyecto de 48) tardaba 9,3 s, casi todo en convertir la frecuencia. Ahora tarda 0,47 s en total; el conversor nuevo, unos 0,16 s, con el error a −141 dB.
- La ventana *Import* de Ardour ya no existe. Si algo tarda más de 0,8 s sale el panel de progreso de Logic; no tiene Cancel.
- **File** como en Logic. *Settings*, *Key Commands*, *Sound Library* y *Quit* pasan al menú **OpenLogic**, delante de File, como el menú *Logic Pro* del Mac.
- **Project Settings** con las 11 pestañas y las medidas de Logic, en ventana aparte. Lo que aquí no hace nada sale apagado.
- **Proporciones medidas en el monitor del usuario** (`visual-logic13.md`, 15 bis): cabeceras de 325 px en vez de 492, inspector de 180 en vez de 235, letra *Medium* y fila del título más baja. Sin barras de color en las cabeceras; se encienden en *Configure Track Header*.
- **El LCD siempre va en el centro de la ventana.** *Rewind* y *Forward* salen de la barra, como en Logic; siguen en `,` y `.`.
- **Repetir y alargar una región por su borde derecho** funciona también en pistas bajas, donde solo se podía alargar. Era por lo que no salía con MIDI.
- **Corregido:** un VST2 estéreo que también acepta MIDI dejaba mudo el canal derecho en una pista mono. Medido antes y después con Little Radiator y EchoBoy Jr.

### 28-12-2026, segunda tanda: **compilado y visto en el programa** (copia de *Prueba VST*)
- **Tiras del inspector:** botones de 70, centrados en la mitad que les toca. Ya no dependen de un inspector de 235.
- **Líneas negras de 2 px** a la derecha del inspector, del Browser y de la Library, y bajo la barra de control.
- **Inspector y Browser:** se ensanchan y se estrechan por su borde; 40 px más allá del mínimo, se ocultan. Inspector, de 180 a 360 (el máximo es a criterio).
- **Regla:** en canciones muy largas, un número cada 64 compases (o los que hagan falta para dejar unos 45 px) y una línea corta en medio. Las líneas de las pistas siguen a las de la regla.
- **Project Settings:** *When beginning:* cabe, pestañas seguidas y centradas, e iconos propios de General, MIDI, Score, Movie, Synchronization y Assets.
- **Repetir una región MIDI:** las copias usan el contenido de la original. Salen apagadas y sin nombre, Loop las quita y editar la original las cambia. Las de audio tampoco llevan ya nombre. Las repeticiones MIDI hechas antes siguen siendo regiones sueltas.
- **Undo tras importar** quita también la pista, y Redo la vuelve a crear.
- **Flex:** al apagarlo, cada pista vuelve a su altura si no se cambió entretanto.
- **Número 0** de las pistas al abrir: el número se calcula antes de dibujarlo.
- **Importar:** barra azul en el LCD. Si, por lo que lleva hecho en ese PC, faltan más de 4 s, sale la ventana de dos barras.
- **Customize Control Bar and Display…** y clic derecho en el LCD. Replace, Solo, Varispeed y Free Tempo dejan de verse de partida, como en Logic; se encienden ahí. KEEP/ADAPT pasa a ser un clic en esa palabra.
- **Arrastrar instrumentos** del Browser, y sus ajustes, al hueco bajo la última pista. Visto con un instrumento; con un ajuste, no.
- **Fluidez:** 144 fps quieto y al reproducir, 143,7 al desplazar, 142–144 en el zoom. **En vertical, 124–130** (el 26-12 daba 142): causa sin buscar.

### 28-12-2026, servidor MCP: compilado y probado
- El servidor que ya traía Ardour gana acciones, menús, diálogos, Flex, importar y exportar, y solo escucha en este PC. Sirve para probar el programa sin ratón. Detalle en `ardour-cambios.md`.
- Probado sobre una copia: acciones, menús, diálogos, Flex, importar (audio, MIDI, MusicXML, XML de Final Cut 7) y exportar (WAV, AIFF, MP3, FLAC, MIDI). Do-Re-Mi-Fa pedido en Flex Pitch y medido en el WAV: exacto. Bounce, Export y los Quantize de Flex Pitch siguen bien desde su ventana.
- **Fallo corregido en Bounce y Export:** `Overload Protection Only` subía el volumen a 0 dB, igual que `On`. Ahora solo baja lo que se pasa.
- Sin probar: un AAF de verdad (no hay ninguno), un FCPXML y escuchar el resultado de oído.

### 28-12-2026, sonidos de Logic: compilado y probado
- **Sound Library** como la de Logic: tarjetas grandes, secciones, ficha de cada paquete y *Manage Packs*. Lee la biblioteca que el usuario tenga en su PC (`Documentos\Logic-Pro-Library-bundle` se encuentra sola). Las portadas son dibujos propios; se pueden poner las de uno en `Covers\<paquete>.png`. Remove (a la papelera) no se ha probado con esa biblioteca.
- **Browser:** 6743 sonidos, los mismos que en Logic (4874 loops y 1869 one-shots), con filtros por instrumento y búsqueda por género, tonalidad y paquete.
- **Suenan todos:** se convierten los AAC y se limpian los archivos que libsndfile no sabe abrir. Leídos los 6743 de principio a fin; ninguno falla ni está mudo.
- **Loops al tempo del proyecto**, sin cambiar el tono, al oírlos y al añadirlos. No siguen un cambio de tempo posterior.
- **Arrastrar sonidos** del Browser a las pistas: no se soltaban. Arreglado y visto.
- **Corregido, de Ardour:** los nombres de tres o cuatro letras (`Bass`, `Pad`) pasaban por archivos de audio.
- Detalle en `biblioteca-logic.md`.

### 28-12-2026, Piano Roll: compilado y visto en el programa
- **Automation/MIDI** completo, según el video del usuario y su Logic: velocidad, controladores, Pitch Bend, Aftertouch y Program Change de la región, y volumen, pan, mute y plug-ins de la pista (`logic_lane`). Antes solo mostraba la velocidad.
- **Collapse Mode:** solo las filas de las notas usadas.
- Herramienta *Automation Select*. El inspector del Piano Roll se desplaza con la rueda si el carril lo tapa.
- Cómo es en Logic: `logic13-en-vivo.md`. Qué falta: `pendientes.md`.

### 29-12-2026: compilado y probado
Visto en el programa, o medido, sobre copias de *Prueba VST* y *Paper Moons*. Menús y aspecto, copiados del Logic 13 del usuario.
- **Undo** de mover y ordenar pistas, y de sacarlas de un Track Stack. Meterlas o sacarlas arrastrando, sin probar.
- **Shuffle, Slip y Rotate** de regiones, con su Undo. Rotate escribe un archivo nuevo en las de audio.
- **Alternativas de pista:** letras, *Show Inactive* y *Delete Inactive*. Ya no se mezclan con las tomas. Falta escuchar una inactiva sin activarla.
- **Marquee:** el menú de Logic en lugar del de Ardour. Vistos el menú y Mute; Crop, Join, Bounce y los transitorios, sin probar. Los nombres en inglés de su submenú Select no están comprobados.
- **VCA:** *Create New VCA*, su ranura y su tira. No tiene Undo ni automatización a la vista.
- **Relative:** segunda curva tras el fader (`Route::relative`). Medida: 0 a −12 dB exacta, también al reabrir. Grabarla moviendo el fader, sin probar.
- **Plug-ins:** *Save As Default* y *Recall Default*, sin probar.
- **Afinador** en *Customize Control Bar*: 2 cents de error como mucho en 126 tonos. Sin el botón `M`.
- **Export Audio to Movie:** la imagen no se recomprime; 200 de 200 fotogramas idénticos.
- **Flex con una voz real,** medido con un analizador aparte: sin tocar notas, idéntico al original; +2 semitonos, 199,8 cents; Pitch Correction al 100 %, 2,4 cents de error mediano. **Comparado con Logic 13 sobre la misma voz:** menos de 3 cents de diferencia en cada nota, el mismo color al mover formantes, y los seis modos de tiempo con el mismo reparto de frecuencias (Speed y Tempophone, idénticos a la décima de dB). Falta oírlo. **Vibrato** rehecho con la regla de Logic. **Notas detectadas:** en una voz en seco, el mismo semitono el 94–95 % del tiempo; en una producida, el 80 %. Los silencios ya no se tapan.
- **Flex, al mover una nota:** se estira también la anterior, como en Logic, y la voz que entra tras un hueco estirado ya no sale 10 cents baja.
- **Ventana de plug-ins como en Logic 13:** dos filas, Side Chain, Undo y Redo propios, View (Controls o Editor), eslabón, pie con el nombre grande y borde blanco.
- **COFFEE The Pun entre Mac y Windows:** entra y sale con sus ajustes, visto en las dos ventanas. Antes solo se había simulado, y no funcionaba. El LA-2A usa la misma ficha, sin comparar sus controles.
- **Flex en `.logicx`:** modo, controles, marcadores y notas con sus seis ajustes, al importar y al exportar. Lo exportado se abre y suena igual en Logic 13.
- **ARA 2** para plug-ins VST3, probado con el de Celemony (`ara.md`). Melodyne lo probará el usuario cuando lo tenga.
- **`.logicx`:** la tonalidad salía siempre en Do mayor. Corregido y visto en Logic 13.

## 2. Qué se corrigió

### Corregido y visto en el programa
**Proyectos y cierres**
- El proyecto no se podía reabrir tras cambiar el modo o el pan de un envío.
- Al guardar desde el aviso de cierre, y en las copias automáticas, se perdían el modo Flex, la tonalidad, los iconos y Varispeed.
- El programa se cerraba al salir mientras cargaba un proyecto o tras abrir Track Alternatives.
- También se cerraba al estirar una nota hacia la izquierda y al mover el ratón durante el arranque.

**Sonido y plug-ins**
- COFFEEPUN dejaba la pista muda al abrir un proyecto.
- La ventana de un plug-in se abría con parte fuera de la pantalla.
- Al cambiar de dispositivo de audio, las pistas perdían su entrada.

**Edición**
- Separate MIDI Events separa todas las regiones elegidas y muestra su progreso; Undo y Redo incluyen las pistas creadas.
- La línea de reproducción saltaba al arrastrarla.
- La región grabada va pegada al cabezal y sale con su nombre final.
- Las notas graves no se dibujaban en Tracks si otra región usaba otras alturas.
- `Ctrl A` no elegía nada si la pista elegida estaba vacía.
- La tecla `Y` activaba un modo de Ardour que estropeaba el ratón.

**Interfaz**
- Los menús abiertos cerca de abajo quedaban bajo la barra de tareas.
- La ventana crecía 31 px en cada arranque.

### Corregido, pero sin volver a mirar
Compilado; falta confirmarlo en el programa.
- Automatización: mover un punto en vertical recta y arrastrar el tramo entre dos puntos.
- Carpeta de tomas y aviso de recuperar tras un cierre inesperado.
- Grabar encima: que el Piano Roll pase a la región nueva y Event no muestre las tapadas.
- Smart Controls pedía un plug-in cuando ya había uno.
- Nombres de región como `Take6_Inst 1-4.1`.
- Teclas heredadas de Ardour: `0`, `9`, `1`, `2`, `8` y `J`.
- Smart Tempo: ventana en blanco y tempo inventado en regiones en silencio.
- Cabecera de pista que decía `Latch` estando en `Trim`.
- Pincel y Step Sequencer se saltaban celdas al arrastrar rápido.
- Orden de las pistas en MusicXML y Final Cut.
- Nombres de las categorías de Audio FX.

## 3. Qué falta

### Por arreglar
#### Visto al probar el 28-12-2026
- [ ] **Barra de menús:** con uno abierto, pasar el ratón por otro no lo cambia (visto una vez, con el ratón movido por programa). *Los menús claros se quedan así: lo decidió el usuario el 28-12-2026, aunque en su Mac sean oscuros.*
- [ ] **Avisado por un amigo del usuario:** Voxengo Marvel GEQ dejó la pista sin sonido y, al quitarlo, solo sonaba el lado izquierdo hasta mover el pan a +4. Lo del derecho mudo con el efecto puesto está corregido; **lo de después de quitarlo no se ha reproducido**. Falta saber si era VST2 o VST3 y si el audio era mono o estéreo.
- [x] **La segunda pista grababa silencio** (le pasó a un amigo del usuario con la 0.6.0). Al crear varias pistas de audio, cada una escuchaba la entrada siguiente, y con un solo micrófono solo sonaba la primera. Desde el 31-12-2026 todas escuchan la elegida, y *Ascending* sale desmarcado, como en Logic. Está en la 0.6.0 y en la 0.7.0 publicadas.
- [x] **Record sin ninguna `R` encendida** graba en la pista elegida, y su `R` se apaga al parar. Si ya hay una armada, graba solo esa. Compilado y probado el 29-12-2026 con audio y MIDI, sin tocar notas.
- [~] **Lo grabado cae tarde** (56 ms con WASAPI a 512; sin prioridad para el usuario). Ya existe *Settings ▸ Audio ▸ Recording Delay*, de −5000 a 5000 samples: con −1000 y +1000 lo grabado se mueve exactamente eso. Viene en 0: hay que ajustarlo a mano. Sin ver: el control en la ventana.
- [x] **FL Studio ASIO:** cerrado por el usuario (28 y 29-12-2026). ASIO sigue siendo el de partida. El ruido del micrófono medido el 28-12 es del controlador; no se ha vuelto a medir.
- [~] **Multi-Output de los instrumentos:** MONSTER Drum funciona bien, dicho por el usuario el 29-12-2026: ya no es un fallo. La opción *Multi-Output* del menú sigue apagada; queda como función por hacer, sin prioridad.
- [x] **Undo no deshacía mover una pista.** Arreglado y visto el 29-12-2026.
- [ ] **Desplazar en vertical:** 124–130 fps con *Prueba VST*, y el 26-12 daba 142. Da lo mismo con el inspector oculto; no se sabe qué cambio lo trajo.
- [ ] Zoom con un audio largo: 120–129 fps, por debajo de los 144.
- [ ] Repetir la medida de fluidez con muchas pistas de Serum 2 (dio 100–130 fps mientras se usaba el programa).

### A medias
- [ ] ASIO: probar una interfaz de verdad, desenchufarla y ver el paso a WASAPI. Si falla con el programa ya abierto solo sale un aviso: no cambia a WASAPI.
- [x] `Open Movie`: Export Audio to Movie. Queda sacar la película del proyecto.
- [x] Track Alternatives: Show Inactive y Delete Inactive.
- [ ] Freeze en Source Only, sin probar.
- [ ] Free Tempo: tres de sus cuatro opciones y una interpretación real.
- [ ] Sound Library: añadir la carpeta `Samples`.
- [x] El menú de una selección de rango ya es el de Logic.

### Por comprobar
- [~] **`Alt` + borde de una región, para estirarla con Flex** (30-12-2026): compilado y probado con Speed (FX) y sin Flex. Falta con los demás modos, MIDI y Bounce; ver `flex.md`.
- [x] **Cabezal, arrastre y vista** (30-12-2026): el cabezal no se queda clavado, Catch se enciende solo, la original se atenúa al mover una región, y el zoom y el desplazamiento valen a mitad de un arrastre. Detalle en `fallos.md`.
- [x] **Interfaz como Logic** (30-12-2026): la cabecera flota al moverla, estirado en vivo, cursores propios y zoom de 65 a 114 fps. Lo que queda, en `pendientes.md`, *Pulir la interfaz*.
- [ ] **Importar proyectos de Logic (`.logicx`):** compilado y probado, también con proyectos reales. Falta probar marcadores, arrastrar la carpeta, el menú y escucharlo. Ver `formato-logicx.md`.
- [ ] **Proporciones:** vistas y bien las cabeceras normales, con Flex y con automatización, el LCD centrado en modo normal, en Custom y con el Browser abierto, y la letra. Faltan Freeze, Track Stacks y pistas altas. El Piano Roll y el Mixer no se han medido todavía.
- [ ] **Flex, de oído:** medido con dos voces reales y comparado con Logic 13; falta escucharlo.
- [ ] **Ventana de plug-ins:** volver de Controls a Editor, el eslabón, ventanas estrechas y el sonido por Side Chain.
- [ ] **ARA** con Melodyne: lo prueba el usuario cuando lo tenga.
- [ ] Mixer: filtros, Group, órdenes de envíos y opciones de Bounce in Place.
- [ ] Órdenes de los menús Edit, Track, Navigate y Mix, y Select del Piano Roll.
- [ ] VST: Add VST Folder, Full Reset & Rescan, Change Instrument y plug-ins colgados.
- [ ] Insert Time y Cut Time, Save A Copy As, Save as Template, Clean Up e importar AAF.
- [ ] Soltar archivos desde el Explorador de Windows.
- [ ] Dispositivo de audio nuevo que no arranca: que vuelva al anterior.
- [~] Detección de Flex Pitch: comparada con Logic en dos voces. En la producida coincide el 80 %; Logic parte en más notas las oscilaciones lentas.
- [ ] Library: guardar y borrar.
- [ ] De oído: Varispeed, Multi-timbral y el glissando del Piano Roll.

### Por programar
- [~] **Instrumentos en VST3** (`plugins/`, decidido por el usuario el 30-12-2026: todos en VST3 desde ahora). **ES M** hecho: instalado y probado en OpenLogic; falta oírlo. Ver `es-m.md`. **ES P** hecho, instalado y probado en OpenLogic. Los dos comparados onda contra onda con Logic y corregidos. Ver `es-p.md`. **ES E** hecho, instalado y probado en OpenLogic: el más parecido de los tres. Ver `es-e.md`. **ES1** hecho, instalado y probado en OpenLogic. Ver `es1.md`. **Retro Synth** hecho, instalado y probado en OpenLogic, con tablas propias. Ver `retro-synth.md`. **EFM1, Klopfgeist y Test Oscillator** hechos, instalados y probados en OpenLogic. Ver `efm1.md`, `klopfgeist.md` y `test-oscillator.md`. **Vintage Electric Piano, Vintage Clav y Vintage B3** hechos, instalados y probados en OpenLogic: a 2–3,5 dB de Logic de fábrica. Ver `teclados-clasicos.md`. **ES2, EVOC 20 PolySynth y Drum Synth** hechos, instalados y probados en OpenLogic; con Logic solo se comparó el sonido de fábrica. Ver `es2-evoc-drum-synth.md`. Falta oír los seis. Quedan Sculpture, Ultrabeat y Alchemy, que no se han empezado. Quick Sampler se hizo en LV2 y se convierte después.
- [~] **Big Dipper**, primer efecto en VST3: reverb y delay según una máquina de 1978. Instalado y probado en OpenLogic; falta oírlo y el *Mono → Stereo*. Ver `big-dipper.md`.
- [x] **Subir `main` a GitHub:** hecho el 31-12-2026, pedido por el usuario. Antes: Orden: 1) el amigo termina todos los efectos en `efectos-vst3`; 2) se traen a `main` y los verificamos nosotros; 3) se sube todo. Hasta entonces el arreglo del Side Chain (`efectos/nucleo/vst3.cpp`) está solo en este PC.
- [~] **43 efectos de Logic en VST3** (`efectos/`, hechos por el amigo del usuario en la rama `efectos-vst3`, traídos a `main` el 30-12-2026). Desde el 31-12-2026 todos tienen Bypass, en `efectos/nucleo/vst3.cpp`: **cambio nuestro, que no está en su rama; vigilarlo al fusionar**, como el del Side Chain. Se compilan con `herramientas/efectos.sh plugins/build/efectos`. Los 26 primeros suenan en OpenLogic y conservan sus valores al reabrir; ventanas vistas dentro: Compressor y Delay Designer. Corregido: con Side Chain en None, el Noise Gate enmudecía la pista, y Compressor, Expander y AutoFilter no seguían su sonido. Falta oírlos, compararlos con Logic aquí y probar el Side Chain con otra pista elegida.
- [~] **Ventanas de VST3 que cambian de tamaño:** se quedaban 14 píxeles cortas de alto, por el pie nuevo. Corregido en `vst3_hwnd_plugin_ui.cc` el 30-12-2026, sin compilar. También el menú View del Channel EQ.
- [~] **Quick Sampler,** primer instrumento propio: motor y ventana escritos el 30-12-2026. Ya va en el programa (LV2), **sin ver la ventana**. El motor, probado aparte contra Logic 13. Faltan Slice, Recorder, Flex y usarlo al arrastrar audio y al importar `.logicx`. Ver `quick-sampler.md`. Los efectos de audio los hace otra persona.
- [~] **`.logicx` en los dos sentidos:** importa y exporta, y Logic 13 abre lo exportado (*File ▸ Export ▸ Logic Project…*), con Flex y con los ajustes de COFFEE The Pun. Tomas, crossfades y automatización de plug-ins, hechos. **Falta:** conservar lo que OpenLogic no entiende. Sin comprobar: abrir en Logic las fichas de plug-in de la última versión compilada, los controles del LA-2A, The God Particle en un Mac y escuchar lo exportado. Ver `plan-logicx.md`.
- [x] **Grupos:** los creados desde el Mixer o al importar no se guardaban con el proyecto. Arreglado el 29-12-2026; el del menú del Mixer, sin probar.
- [x] **Ventanas de exportar como las de Logic** (hecho el 30-12-2026; faltan M4A y CD, y compararlas en vivo): exportar en WAV, Bounce y las demás de *File ▸ Export*. Ver `pendientes.md`.
- [ ] **Mixer:** Undo propio, atajos y Binaural Panner.
- [ ] **Edición:** Similar Regions, Auto Set Locators, Alignment Guides y Drag en Shuffle R y L.
- [ ] **Tempo:** Smart Tempo de la región y Tempo: Variable.
- [ ] **Plug-ins:** Load… y tamaño de 50 a 200 %.
- [x] **Primer arranque:** *Welcome to OpenLogic* ya no existe (30-12-2026).
- [ ] **Otros:** buscador en los menús, modos nuevos del LCD y filtros de la lista Event.

### Pedido por el usuario el 31-12-2026
- [~] **Encendido y apagado de plug-ins, automatizado** (31-12-2026): entra de Logic, suena y vuelve. Probado con COFFEE The Pun y nuestro Compressor. Los 43 efectos propios tienen ahora Bypass. Detalle en `formato-logicx.md`.
  - Corregido de paso: al exportar, los controles automatizados de nuestros plug-ins iban con otro número; y un VST3 que pedía reiniciarse desde el hilo del sonido no era atendido.
  - **COFFEE mudo** en `las.logicx`: en Logic también calla (31-12-2026). Sus mandos están guardados a 0; no es un fallo nuestro.
  - **Mute automatizado de un envío** y **Bypass de nuestros instrumentos**, hechos el 31-12-2026.
  - Falta abrir en Logic lo exportado y recuperar la automatización de los plug-ins que Logic no conoce.
- [ ] **Rama `mixer-envios-buses`** de GitHub (shardans, 26-12-2026), sin juntar: 61 efectos en LV2, efectos MIDI, Scripter, envíos y buses. Choca con `main` en al menos seis archivos. Sin compilar ni probar. Decidir qué se aprovecha.
- [~] **Importar mejor los proyectos originales de Logic, sobre todo el Flex.** Cuidar los detalles y comparar cada proyecto con el original en Logic. Ver `formato-logicx.md` y `flex.md`.
  - **Tiempo del Flex** (31-12-2026), **compilado y probado**: las regiones duran lo que en Logic, los marcadores sujetan el tiempo también en Flex Pitch, y cuentan los puntos de fuera del recorte. Lo mismo al exportar y en los crossfades. Medido aparte con las 62 regiones con Flex de un proyecto real: el desvío máximo pasa de 838 ms a 0,01 ms, sin perder ninguna de sus 472 notas.
  - **Afinación** (31-12-2026): comprobada contra lo que exporta Logic 13. Quedan 5 notas con deslizamientos cortos a unos 20–50 cents. Falta *Tuning* de Project Settings, que necesita un proyecto de control hecho en el Mac.
  - **Play que no hacía nada, o se quedaba en bucle** (31-12-2026): arreglado. Dos hilos del sonido se esperaban para siempre (`Graph::process_tasklist`), un fallo de Ardour que casi solo salía con el Varispeed encendido. Comprobado al abrir y al importar, sin cortes ni chasquidos en la señal.
  - Con el Varispeed a más de 1, cada bloque se parte en dos (512 + 15 muestras) y todo se calcula dos veces. Con este proyecto, un 40–45 % de carga. Se podría juntar si hiciera falta.
  - **Nivel de los instrumentos** (31-12-2026): exportados sin efectos salen de 7 a 27 dB más bajos que en Logic. Sin investigar si es el instrumento o el fader.
  - **Cierre inesperado** al importar justo después de abrir (31-12-2026): una vez de seis, sin reproducir con el depurador.
  - **Transposición y retardo de las regiones de audio** (31-12-2026), **compilado y probado con +4, Undo y Redo**; el retardo, solo aparte: antes se perdían sin avisar. La transposición la hace Flex, en todos los modos, y se ve y se cambia en el inspector (*Transpose*) y en el título; al ponerla se enciende Flex, como en Logic. El retardo mueve la región a donde se oye. Medido aparte: +4 semitonos con menos de 0,5 cents de error, y leído, escrito y releído con la muestra `v046`.
  - **Retardo de las regiones MIDI y cambios de BPM** (31-12-2026), compilado y probado con una copia de ese proyecto con tres tempos y dos retardos puestos a mano: 124 de 133 regiones y 443 notas de Flex a menos de 0,1 ms; las otras 9 son crossfades.
  - **Los números del inspector se escriben** con doble clic (31-12-2026): probado en *Transpose* y *Gain*.
  - **Cuantización, swing, Strength, Range, Flam, Dynamics y Gate de las regiones MIDI** (31-12-2026), compilado y probado: las notas entran ya donde suenan. Con ajustes puestos a mano en una copia, 71 regiones y 702 notas iguales a un cálculo aparte. Lo que no se conoce sale en el aviso final: Swing B a F, Legato y Gate Fixed.
  - **Curva de los fundidos:** se lee el número, pero no se sabe su forma ni su sentido; se avisa. Necesita el Mac.
  - **Tomas, comps y alternativas de pista** (31-12-2026), compilado y probado: las tomas y los comps que no suenan van a los carriles de la pista, con el nombre de Logic. Las tomas, con `TAKES3`, hecho en Logic 12.2; las tomas MIDI y las alternativas, con `MIDITAKES` y `UNPACK`, también de Logic. Las muestras están en `referencias/logicx-publicos`. No entran las tomas de una alternativa inactiva, solo lo que sonaría.
  - **Cambios de BPM:** confirmados con `F2_tempomap`, hecho en Logic.
  - **Efectos en gris que no estaban en la lista:** ChromaGlow y SubBass.
  - **Falta, de tono y tempo:** con el Mac, curvas de BPM, pista *Transposition*, cambios de tonalidad y Fine Tune.
  - **Probado en el programa** con el proyecto de 42 pistas: 62 regiones y 472 notas a menos de 0,1 ms del archivo, igual tras guardar y reabrir, y tras exportar a `.logicx` y releer (6 ms en cuatro finales con crossfade). En las voces exportadas, 339 de 345 notas a menos de 20 cents, sin silencios ni chasquidos. El Bounce satura en 675 muestras.
  - **Visto de paso:** Logic pinta más anchas las regiones muy cortas del resumen de un grupo.
  - **Falta:** oírlo; abrir en Logic lo exportado (sin Mac por ahora); y saber dónde guarda Logic la casilla *Flex* de cada región.
- [x] **`.logicx` como formato definitivo de guardado** (31-12-2026): los proyectos nuevos, *Save As* y los importados se guardan como `Nombre.logicx`, probado con Logic 13. Ver `formato-logicx.md`, *Guardar*.
  - Las tomas, los comps y las alternativas se escriben, y Logic los enseña como suyos (audio y MIDI).
  - Si Logic cambia el proyecto, se lee lo de Logic y se ponen otra vez los plug-ins que no conoce, en su sitio y con sus valores. Probado con un LV2 y un VST2. No vuelve su automatización.
  - Se abre soltándolo en el icono del programa (probado), en la ventana del programa o en la de inicio, y desde *Open* al entrar en la carpeta: **estas tres, sin probar**, porque hay que arrastrar desde el Explorador. Si Logic lo ha cambiado, pregunta cuál abrir: sin probar. Sin doble clic: en Windows es una carpeta.
  - Los proyectos guardados antes siguen como carpeta hasta *Save As* o *Rename*.
- [x] **Ganancia de las notas en Flex Time** (31-12-2026): −12 y +6 dB exactos en Polyphonic, Monophonic y Slicing.
- [ ] **Terminar los instrumentos virtuales:** Sculpture, Ultrabeat y Alchemy, sin empezar, y Quick Sampler, a medias.
- [ ] **Acercar aún más los instrumentos virtuales ya hechos a los de Logic Pro:** ES M, ES P, ES E, ES1, ES2, Retro Synth, EFM1, EVOC 20 PolySynth, Drum Synth, Klopfgeist, Test Oscillator, Vintage Electric Piano, Vintage Clav, Vintage B3 y Quick Sampler. Los que menos se han comparado son ES2, EVOC 20 y Drum Synth (solo el sonido de fábrica) y los tres teclados clásicos (a 2–3,5 dB de Logic).
- [ ] **Terminar los demás efectos de sonido:** Pedalboard, Amp, Bass Amp, Space Designer, ChromaVerb, Phat FX, Exciter, Pitch Correction, Pitch Shifter y SilverVerb siguen en gris al importar. Falta repasar si queda alguno más de Logic.
- [ ] **Bibliotecas de Apple que faltan:** copiarlas y averiguar cómo se almacenan. Hoy hay 16 paquetes. Solo en el PC del usuario: no van al repositorio ni a los paquetes de OpenLogic. Ver `biblioteca-logic.md`.
- [ ] **Más a futuro: importar proyectos de FL Studio (`.flp`).**

## 4. Orden
Propuesto el 31-12-2026; el usuario pidió empezar por el 1.
1. **Importar mejor los `.logicx`, sobre todo el Flex.** Hecho casi todo, con tomas, crossfades y automatización de plug-ins; ver el apartado 3. Sigue el nivel de los instrumentos.
2. Conservar lo que OpenLogic no entiende. Antes que el 3, o al guardar se perdería.
3. ~~`.logicx` como formato definitivo de guardado~~: hecho el 31-12-2026.
4. Bibliotecas de Apple que faltan.
5. Terminar los instrumentos: Quick Sampler, Ultrabeat, Sculpture y Alchemy.
6. Acercar a Logic los ya hechos, empezando por ES2, EVOC 20, Drum Synth y los teclados clásicos.
7. Repasar lo corregido sin volver a mirar, los fallos sueltos y lo que falta por programar.
8. Importar `.flp`.
9. **Al final, comprobación completa del programa, hecha por Claude.** Ver `pendientes.md`. **No empezarla hasta que el usuario lo diga.**

Aparte, los efectos que faltan.
