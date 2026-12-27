# Los tres videos de Logic 11, minuto a minuto

Registro completo de lo que se ve y se dice sobre Logic, en orden. Los tiempos medidos y los menús agrupados están en `videos-logic11.md`; Flex, con todo su detalle, en `flex.md`.

- **Se dice** va en *cursiva*. El resto es lo que se ve.
- Se deja fuera lo que no es de Logic: conversación de la llamada, escritorio y otros programas.
- Nombres en inglés; con (?) los que no se han confirmado en una captura en inglés.
- Se han mirado los fotogramas en los que cambia la ventana de Logic, separados unos 5 segundos (más seguidos en Flex y en los menús). Un gesto de menos de un segundo entre dos de ellos puede faltar.

## v1 (11:54)

### 0:00–1:00 · Proyecto grande y Track Stacks
| Minuto | Qué pasa |
|---|---|
| 0:00–0:26 | Proyecto de más de 40 pistas, a 108,5 bpm con Varispeed a 111,8. LCD en *Custom*: SMPTE, compases, locators, Varispeed, tempo, compás, división, entrada y salida MIDI. Regiones MIDI verdes, audio azul |
| 0:20 | La pila Vocals, cerrada y en Mute: su región resumen (una miniatura de todas las de dentro) sale gris |
| 0:27 | *Lo más importante es poder formar carpetas.* Abre la pila con su triángulo |
| 0:32 | Pila abierta: dentro, Main ×4, Backing ×2 y Chops ×2, con sangría. El carril de la pila y los de dentro llevan un **tinte violeta** (el color de la pila) y el nombre `Vocals` se repite a lo largo. Cada subpista de audio tiene su botón Flex azul |
| 0:36 | Selecciona la pista 33. El Inspector cambia a su canal: EQ en miniatura, instrumento, efectos, envíos |
| 0:46 | Con cuatro pistas seleccionadas, `⇧⌘D`: diálogo **«What type of Track Stack do you want to create?»** con *Folder Stack* ✓ y *Summing Stack*, *Details* desplegado con la explicación, Cancel y Create. La ventana se oscurece |
| 0:49 | Se crea `Sub 1` (?) en la posición 30, cerrada, con la región resumen de las tres que contiene. Las pistas siguientes se renumeran |
| 0:53–0:57 | La deshace. *Así todas las voces las puedo tener ordenadas* |

### 1:01–1:57 · Flex Pitch en una pista con muchos audios
Ver `flex.md`. *Lo más importante realmente, para mí, es el Flex.* *Aunque lo grabes en varias tomas, todo sale aquí.* *En NewTone, en FL Studio, solo editas un audio.* *El cambio se hace en tiempo real; no tienes que exportar.* El editor se abre y se cierra con `E`.

### 1:57–3:05 · Cerrar, abrir y proyecto nuevo
| Minuto | Qué pasa |
|---|---|
| 2:03 | Al salir: aviso *Do you want to save the changes…?*, con Save, Don't Save y Cancel apilados. **Don't Save va en rojo sobre gris** |
| 2:58 | Se abre Logic. Aviso *The last selected audio interface is not available*, con Open Settings y OK en fila |
| 3:01 | Choose a Project, en Recent: miniaturas en cuatro columnas, la elegida con borde y nombre resaltado |
| 3:05 | Proyecto vacío: ventana principal y, encima, Create New Track |

### 3:06–3:47 · Create New Track, opción por opción
| Tarjeta | Opciones | Detalles que salen |
|---|---|---|
| **MIDI** (verde) | Software Instrument | Instrument: *Default Patch* · Audio Output: *Output 1 + 2* · Multi-timbral ☐ con número de partes · Ascending ☐ · Open Library ✓ · dispositivo, con flecha a sus ajustes |
| | External MIDI | *Use External Instrument plug-in* ✓ · MIDI Destination: *Logic Pro Virtual Out - 1* · Ascending ☐ · Audio Input (apagado) · Audio Output |
| **Pattern** (violeta) | Software Instrument / External MIDI | Los mismos que MIDI |
| **Session Player** (mostaza) | Drummer | Drummer Style: *Pop Rock* · Audio Output · Open Library ☐ |
| | Bass Player | Bass Player Style: *Pop Songwriter* · *Use default chord progression for new regions* ✓ · Open Library ☐ |
| | Keyboard Player | Keyboard Player Style: *Freely* · lo mismo que el bajo |
| **Audio** (azul) | Microphone or Line | Audio Input: *Input 1* · Audio Output · Ascending ☐ ☐ · Load Default Patch ☐ · Input Monitoring ☐ · Open Library ☐ · Record Enable ☐ |
| | Guitar or Bass | Los mismos, con patch, monitor y Library **encendidos** |

- El icono de Session Player cambia con la opción: batería, bajo o teclado.
- Abajo: `?`, *Number of tracks to create* con el foco puesto, Cancel y Create.
- Al pulsar Create, la pista aparece detrás **antes** de que se vaya el diálogo.

### 3:47–4:47 · Grabar y Flex Time
- 3:47 Pista Audio 1. Region inspector: Mute, Loop, Quantize, Q-Swing, Transpose, Fine Tune, Pitch Source, Flex & Follow, Gain, More. Track inspector: Icon, Channel, Freeze Mode *Pre Fader*, Q-Reference ✓, Flex Mode *Off*.
- 3:48–3:56 Graba con cuenta previa. La región se llama como el proyecto, `_1#01`, y las tomas siguientes `#02`. Al terminar, **la vista se acerca sola** a lo grabado.
- 3:58–4:47 Flex Time, en `flex.md`. *Lo que más uso es el Flex Pitch y el Monophonic; sirve para ajustar el timing. Se refleja arriba de inmediato.*

### 4:47–7:03 · Flex Pitch y segunda toma
En `flex.md`. En 6:28 sale el **clic derecho en una región de audio** (`h-menu-region-audio`):

Mute On/Off `⌃M` (el primero, ya resaltado) · Loop On/Off `L` · Bounce in Place… `⌃B` · dos huecos apagados de recientes (*Recent Item 4*, *5*) (?) | Edit ▸ · Select ▸ · Playback ▸ (?) · Folder ▸ · Name and Color ▸ | Move ▸ · Trim ▸ · Split ▸ · Bounce and Join ▸ · Convert ▸ | Chords ▸ (apagado) · Processing ▸ · Automation ▸ · MIDI Transform ▸ (apagado) · Tempo ▸ · Export ▸

Es decir: arriba, **las cinco últimas órdenes usadas**; Logic las va cambiando.

### 7:04–7:56 · El LCD y los menús
| Minuto | Qué pasa |
|---|---|
| 7:12 | Al pasar por el compás del LCD salen flechitas arriba y abajo: se arrastra en vertical |
| 7:16 | Ayuda bajo el cursor: *Playhead Position (Bars/Beats)* (?) |
| 7:24 | La flecha de la derecha abre el menú de modos. Pasa a *Beats & Time*: `2 3  01:00:03` |
| 7:30 | *Beats & Project (Large)*: posición de cuatro cifras `2 3 1 121`, tempo, compás y tonalidad |
| 7:34 | *Custom*: dos filas de todo. **El LCD se ensancha y empuja a los botones de al lado** |
| 7:43–7:47 | Menú Logic Pro ▸ Settings ▸: General…, Audio…, Recording…, MIDI…, Score…, Movie…, Automation…, Control Surfaces…, View…, My Info…, Advanced… \| Reset All Settings Except Key Commands… \| Plug-in Manager…, Chord Grid Library… |

### 7:56–10:13 · Library
| Minuto | Qué pasa |
|---|---|
| 8:03 | Botón Library (el primero de la barra): el panel sale a la izquierda del Inspector y empuja las pistas. Onda grande azul arriba |
| 8:08 | Selecciona dos regiones con un marco (relleno azul translúcido) y las borra; la pista se queda con su modo Flex |
| 8:14 | Audio: *User Channel Strip Settings*, 03 Drums and Percussion, 04 Voice, 05 Performance Patches, 06 Studio Instruments, Acoustic Guitar, Effects, Electric Guitar and Bass, Experimental. Drums ▸ Hi-Hat, Kick, Overheads, Snare, Toms, Percussion, Stereo Kit |
| 8:19 | Un nombre recortado enseña el entero en una ayuda al parar el cursor |
| 8:25 | Stereo Kit ▸ Clipped Kit: **el tercer nivel desliza las columnas** y la ruta sale abajo. Con un clic cambian nombre, icono, efectos (Enveloper, Compressor, Channel EQ) y envíos. *Los tambores de Logic son muy buenos* |
| 9:05 | 04 Voice: 60s Vocal Chorus, 60s Vocal Flange, 60s Vocal Phaser, Box Talking, Bright Vocal, Classic Vocal, Compressed Vocal, Dance Vocal, Edge Vocal, Fuzz Vocal, Narration Vocal, Natural Vocal, Slammed Vocal, Telephone Vocal, Tracking Vocal, Tube Vocal, Tuned Vocal, Vintage Vocal, Warm Vocal, Experimental ▸ |
| 9:09 | Percussion: Bodran, Bongos, Cajon, Congas, Shaker, Tambourine, Timbales |
| 9:25 | Acoustic Guitar: Echo Strum, Natural Finger Pick, Natural Flat Pick, Natural Stereo, Natural Strum, Sharp Chorus, Sharp Strum, Thin Strum. Clic derecho en la zona vacía de cabeceras: New Audio Track, New Software Instrument Track, New Session Player SI Track…, New External MIDI Track \| Delete Unused Tracks \| Unhide All (apagado), Toggle Hide View \| Track Header Components ▸, Configure Track Header…, Save as User Defaults, Apply User Defaults, Revert to Defaults |
| 9:32 | Instrumento nuevo: *Classic Electric Piano*, icono verde. **La Library pasa a la lista de instrumentos** y arriba sale *All Sounds* |
| 9:38 | Elegir *Sharp Strum* en una pista de audio la **convierte en una pila** con subpistas; con `⌘Z` vuelve |
| 9:42 | Instrumentos: Bass, Drum Kit, Electronic Drum Kit, Guitar, Keyboards, Mallet, Orchestral, Percussion, Piano, Quick Sampler, Studio Horns, Studio Strings, Synthesizer, Vintage B3 Organ, Vintage Clav, Vintage Electric Piano, Vintage Mellotron, World, Arpeggiator, Cinematic, Legacy. *Lo que tienes seleccionado se cambia; no sale uno nuevo* |
| 9:46 | Arrastra una pista por su cabecera para reordenar |
| 9:51–9:57 | Intenta arrastrar un patch a las pistas: no lo deja. En OpenLogic se mantiene, a petición del usuario |
| 10:05 | Sobre el icono: flechas ← → y un botón en el centro |

### 10:14–11:54 · Varispeed
- 10:18 File ▸ Open Recent. 10:22 *Do you want to close the current project before opening a new one?*: Close, Don't Close, Cancel. 10:27 ¿Guardar?
- 10:35 Clic en `Varispeed` del LCD: Speed Only, Varispeed (Speed and Pitch) ✓, Varispeed and MIDI.
- 10:48 Arrastra la cifra naranja en vertical; ayuda *Varispeed Offset* (?). *Cambia literalmente todo, como un slowed o un nightcore.* El tempo del proyecto no cambia.
- 10:53–11:30 Reproduce: los medidores salen **dentro del deslizador de volumen** de cada cabecera, en verde.

## v2 (31:55)

### 0:00–0:31 · Varispeed en marcha
0:00 baja a 92 bpm mientras suena. 0:10 clic derecho en el LCD: Customize Control Bar and Display…, Apply Defaults, Save As Defaults. 0:18 cambia a *Speed Only*: *solo baja la velocidad*; con *Speed and Pitch* *también cambia el tono*. 0:28 sube a 158.

### 2:09–4:36 · Regiones
| Minuto | Qué pasa |
|---|---|
| 2:16–2:24 | Mueve y copia. Mientras se arrastra, **la vista se acerca** y bajo la última pista sale: *Drag regions here to create audio tracks* (?). En la zona de cabeceras: *…to create instrument tracks* |
| 2:28–2:50 | *Se pega donde lo tienes seleccionado a la izquierda*: pega por error en la pila Vocals y repite con la pista buena |
| 2:45 | Cicla de 13 a 17: la franja amarilla y el botón se encienden |
| 2:52 | Abre el Mixer (abajo, dos tercios de la ventana) y lo cierra |
| 3:04–3:17 | Suelta la región sobre otra pista: *lo corta*. *Esa animación es imprescindible* |
| 3:29 | Borde derecho, abajo: alarga. Etiqueta *Length Change* |
| 3:34 | Borde derecho, arriba: repite. *Loop Stop* y *Repetitions* |
| 3:47 | *Lo que sale en gris está en loop; lo blanco es el original* (notas) |
| 4:00–4:09 | *Es para agrandar el original si quieres poner más notas* |
| 4:26 | Nota después del final: la región se alarga sola. *En FL Studio tocaba extenderlo* |
| 4:31 | Clic derecho en vacío del Piano Roll |

### 4:46–6:51 · Piano Roll
| Minuto | Qué pasa |
|---|---|
| 4:56–5:06 | Menú Edit. «Sacar» ▸: To Playhead (?), Nudge Left, Nudge Right, Slip Left, Slip Right, Rotate Left, Rotate Right, Set Nudge Value To ▸. Por tanto «Sacar» es **Move ▸** y no Bounce. En la región debe de ser lo mismo |
| 5:12 | Al cambiar de menú, **el que se va se funde** mientras el nuevo ya está |
| 5:17, 5:23 | Menús Functions y View |
| 5:28–5:39 | Snap, con la flecha `⌄`. *Recuerda, una flecha* |
| 5:44–5:49 | Botón de zoom automático: *te da el zoom donde existen notas*. Con él, **las notas llenan el editor**; al apagarlo vuelve |
| 5:54–5:59 | Zoom con lupa y con los deslizadores; una ayuda dice el valor (`24 0 2 88`) |
| 6:15 | Clic derecho en Catch |
| 6:24 | Botón de automatización: carril **Automation/MIDI** debajo, con encendido, *Region* y *Note Velocity*. Las velocidades son palos con cabeza redonda, unidos en diagonal cuando suben o bajan |
| 6:39–6:44 | Menú Quantize entero. Además de lo ya anotado: 5-Tuplet/4, 5-Tuplet/8, 7-Tuplet, 9-Tuplet \| 1/16 & 1/16 Triplet, 1/16 & 1/8 Triplet, 1/8 & 1/8 Triplet |

El inspector del Piano Roll en este proyecto: Time Quantize (classic) *1/16*, Strength 100, Swing 50, Scale Quantize *A* · *Major (Ionian)*, Velocity 80.

### 6:51–7:37 · Score y Smart Tempo
- Score: menús Layout, Edit, Functions, View; tres vistas (lineal, envuelta, página). En página, papel con márgenes y el nombre de la pista. El Inspector pasa a Region (Style, Quantize, Interpretation, Syncopation, No Overlap, Max Dots), Event y Part Box.
- Smart Tempo: Edit, View, Catch, nombre; LCD con compás, bpm, `×2 /2` y firma; Tempo *Variable*. Arriba, el total con un recuadro de lo que se ve; abajo, notas verdes y tiempos en naranja. El tiempo bajo el cursor se aclara y salen manijas en su línea, con ayuda (*Scale Selection*…) (?). *Esto nunca lo he usado.*

### 8:07–11:50 · Plug-ins
| Minuto | Qué pasa |
|---|---|
| 8:26–8:56 | Menú de Audio FX. *Estos son los recientes.* Cada plug-in ▸ Mono, Mono→Stereo. Pitch ▸ Pitch Correction, Pitch Shifter, Vocal Transformer |
| 9:02–10:26 | Compressor, sus siete modelos. *También cambia cómo funciona: las curvas, el ataque, el release.* *El FET es un 1176; el Opto, un LA-2A; el Vintage VCA, como una consola grande* |
| 9:33 | Graph: curva y reducción de ganancia, sobre el mismo cristal del medidor |
| 10:26 | Página Side Chain: Detection (Max, Sum), Filter (Off, Listen, On), Frequency, Mode (LP, BP, HP, ParEQ, HS), Q, Gain |
| 10:39 | Menú Side Chain |
| 11:03–11:36 | Ranuras: encender, abrir, cambiar; línea entre ranuras; arrastrar para reordenar |
| 11:41 | Ayuda de una ranura: `Pitch Correction: User Default` y debajo la **latencia**, `[2048 samples = 0 s]` |

### 12:37–16:16 · Step Sequencer
| Minuto | Qué pasa |
|---|---|
| 12:37 | Pista Pattern nueva, *Tough Kit*: región violeta de 4 compases y secuenciador de 16 pasos. Es una pila: Drum Machine Designer con una subpista por sonido |
| 12:47–13:03 | Bombo, rim y hi-hats a golpe de clic mientras suena. **Pulsar un paso selecciona su fila**: el Inspector y la Library pasan a ese sonido |
| 13:06 | `C` enciende el ciclo. *Eso lo uso siempre.* 13:23: estirarlo da la etiqueta *Cycle Range*: Left, Length, Right |
| 13:33 | Velocity / Value: raya clara a la altura del valor en cada paso; el rótulo de la fila pasa a `Velocity` |
| 13:56 | **View:** Zoom Focused Row `⌃Z`, Set Edit Mode To ▸ \| Pattern Browser `⌥⇧B`, Local Inspector `⌥⇧I`, Show Edit Mode Values ▸ \| Show Row Colors `⌥C`, Restore Default Row Colors, Set Step Color ▸ (By Region, By Row ✓) \| Sort Rows ▸ (By Kind, By Kind and Note, By Kind and Name, By Kind and DMD Subtrack ✓ \| Ascending ✓, Descending) |
| 14:06 | **Functions:** Live Recording Options ▸ \| Transpose +1 `⌥▲`, −1 `⌥▼`, +1 octava `⌥⇧▲`, −1 octava `⌥⇧▼`, a la tonalidad del proyecto \| Clear Step `⌃⌫`, Clear Row `⌃⌘⌫`, Clear Row Values ▸, Clear All Row Values ▸, Clear Pattern `⌃⇧⌘⌫` \| Randomize Row Values ▸, Randomize All Row Values ▸ \| Save as Default Pattern Template `⌃⌥⌘D`, Revert to Default Pattern Template `⌃⌥⇧D` |
| 14:20 | **Edit:** Undo, Redo, Undo History…, Delete Undo History \| Cut, Copy, Paste, Delete, Repeat Step `⌘R` \| Copy Row `⌃C`, Paste Row `⌃V`, Paste Steps `⌥⇧V`, Paste Row Settings `⌃⌥⇧V`, Paste to New Row `⌃⇧V`, Duplicate Row `⌘D`, Delete Row `⌘⌫`, Delete Unused Rows |
| 14:28 | Fila desplegada: Velocity (raya y cifra), Repeat (puntos y cifra), Note (`G1`), Octave. Cada subfila gira y sube o baja por su cuenta; al pasar por la izquierda salen `⊗` y `⊕` para quitarla o añadir otra |
| 14:43 | Step Rate: 4, 2, 1, /2, /4, /8, **/16 ✓**, /32, /64 \| 1T…64T \| 1D…64D |
| 14:54 | *Creo que es para grabar con un controlador*: botón de grabar pasos, apagado sin teclado |
| 15:03–15:23 | Botón de encajar filas y zoom vertical. Con filas bajas, la cabecera pasa a **una sola línea** |
| 15:28 | Longitud: 12, 16 ✓, 24, 32, 36, 48, 64 pasos |

### 16:20–21:28 · Settings, pestaña por pestaña
Valores de quien enseña.

**General**
- *Project Handling:* Startup Action *Choose a Template* (Do Nothing, Open Most Recent Project, Open Existing Project, Create New Empty Project, Create New Project Using Default Template, Ask); Default Template; preguntar si cerrar el actual ✓; exportar una sola región MIDI en formato 0; Auto Backup *Last 10 Versions*; Recent Items (None, 5, 10, 15, 20, 30, 40, 50).
- *Editing:* 100 pasos; ediciones de Groove al momento ✓; crear regiones al dividir loops ✓; **seleccionar regiones al seleccionar pista ✓**; seleccionar pista al seleccionar región ☐; botón derecho *Opens Shortcut Menu* (asignable, herramientas, ambos); Force Touch ✓; Pointer Tool in Tracks: Fade ☐, Marquee ☐, Quick Swipe y Take Editing ☐; limitar arrastre a una dirección ☐ ☐; doble clic en MIDI *Piano Roll*; Region Border Trimming ✓.
- *Cycle:* Cycle Pre-Processing *Off*; Smooth Cycle Algorithm ☐.
- *Catch:* al empezar ✓, al mover el cabezal ✓, por posición con Catch y Link ☐.
- *Notifications:* lista de avisos con «no volver a mostrar» y botón para recuperarlos. Uno importa para Flex: ***Do you want to suspend all Flex Pitch edits?*** — al pasar a Flex Time, las ediciones de tono **quedan en suspenso hasta volver a Flex Pitch**.

**Audio**
- *Devices:* Core Audio ✓, salida y entrada distintas, buffer 128, latencia 7,5 ms (2,9 de salida), Recording Delay 0, Processing Threads *Automatic*, Process Buffer Range *Medium*, Multithreading *Playback & Live Tracks*, Summing *High Precision (64-bit)*, Apply. *Puedo conectar la guitarra a la interfaz y escucharme en mis audífonos normales.*
- *General:* aviso de sobrecarga ✓; Sample Accurate Automation *Volume, Pan, Sends, Plug-in*; Automatic Bus Assignment *All Busses*; Software Monitoring ✓; monitor solo en la pista activa ✓; nivel aparte con grabación armada ☐; Dim −20 dB; compensación *All* (Off, Audio and Software Instrument Tracks); Play Pre-Roll ✓; Low Latency ☐, límite 5 ms.
- *Sampler ▸ Misc:* Sample Storage *Original* (32 Bit Float); buscar en *Local Volumes*; Root Key *File/Analysis*; en el nombre *Auto* (1–30); conservar samples comunes ✓. *Virtual Memory:* activa, *Medium*, *Average*.
- *Editing:* crossfade de tomas 20 ms, curva 0; Scrubbing with Audio in Tracks Area ☐; velocidad y respuesta *Normal*.
- *I/O Assignments:* Output, Bounce Extensions, Input. De Quadraphonic a 7.1.4; Default, ITU, WG-4.
- *Audio File Editor:* avisar antes de procesar con el teclado ✓; borrar el historial al cerrar ☐; guardar cambios de selección ✓; guardar normalizaciones ☐; 5 pasos; editor externo.
- *MP3:* 320 kbps; VBR ☐; mejor codificación ✓; filtrar bajo 10 Hz ✓; Joint Stereo.

**Recording:** AIFF, 24-bit (16, 32 float). Al solapar: MIDI *Merge*, audio *Create Take Folder*, con y sin ciclo. Sin ciclo (MIDI): Create Take Folder, Merge, Overlap, Overlap/Merge Selected Regions, Create Tracks, Create Track Alternatives. Con ciclo: Create Take Folder, Merge, Merge Only Current Recording, Create Tracks, Create Tracks and Mute, Create Track Alternatives. Replace: *Region Erase*.

**MIDI:** *General* (MIDI 2.0 ☐; Stop externo termina la grabación ✓; Reset All MIDI Drivers; articulaciones), *Reset Messages* (controles 64, 4, 2 y 1, aftertouch y pitch bend; aparte para MIDI externo), *Sync* (retardos, MTC, MMC), *Inputs* (puertos con casilla).

**Score:** selección en color ✓; pulgadas ☐; doble clic *Note Attributes*; color de selección; cámara a portapapeles o PDF; dividir notas en voces ☐, en C3.

**Movie:** desfase 0; caché *Medium*, 40 MB; usar la salida de Logic ☐.

**Automation:** mover con regiones *Never* (Always, Ask); incluir colas ✓; nodo al recortar en valores constantes ✓; Pencil *Hold Option for stepped editing*; Snap Offset −5 ticks; Ramp Time 200 ms; Write pasa a *Touch* (Off, Read, Touch, Latch, Write); escribir Volume, Pan, Mute, Send, Plug-in ✓, Solo ☐; Quick Access *Off*.

**Control Surfaces ▸ Help Tags:** nombre y valor largos ✓; 2,0 s; varias informaciones ✓; unidades ✓. Botones a Controller Assignments y Setup.

**View**
- *General:* Appearance *System Setting*; menús locales grandes ☐; inspectores grandes ☐; cabezal ancho ☐; Show Help Tags ✓; ritmos y tiempos en las ayudas ☐; valores por defecto ☐; Show Animations ✓; Middle C *C3 (Yamaha)*; tiempo *SMPTE/EBU with Subframes*; tempo *BPM (Maelzel)*; reloj `1 1 1 1`; datos *MIDI 1.0*.
- *Tracks:* número de pista o compás al desplazar ☐; colores *Fixed*, *Individual*, *Fixed*; fondo *Dark*; rejilla automática ✓; loops sombreados ☐; botón `+` junto a regiones Session Player ✓.
- *Mixer:* abrir al insertar ✓; recientes ✓; pico 800 ms; retorno 11,8 dB/s; orden de canales.
- *Editors:* Piano Roll, fondo claro ☐.

**My Info:** compositor, artista, álbum, playlist. **Advanced:** *Enable Complete Features* ✓ con lo que añade cada grupo.

### 21:34–25:26 · Abrir otro proyecto y guitarras
| Minuto | Qué pasa |
|---|---|
| 21:39 | File ▸ Import ▸ |
| 21:44 | Open Recent ▸, con *Clear Menu* |
| 22:06–22:16 | Cierra uno y abre otro; ventanita con `"Channel EQ"` |
| 22:22 | Pistas altas: el icono crece y pasa **debajo del nombre** (batería, amplificadores) |
| 22:29–22:46 | *Uso Logic, más que nada, para grabar: los amplificadores vienen muy bien.* Amp Designer con el menú de micrófonos: Condenser 87, Condenser 414, Dynamic 20, 57, 421, 609, Ribbon 121 |
| 23:07–23:21 | Doble clic o `E` abren y cierran el Piano Roll. *Es más cómodo; es instantáneo* |
| 23:18 | Batería: en vez de teclas, **los nombres de cada pieza**; notas naranjas; todas las regiones seguidas |
| 23:30–23:45 | *Todo lo del canal sale aquí, no hay que abrirlo por separado como en FL Studio* |
| 23:48–24:58 | Doble clic en audio: Flex. En `flex.md` |
| 25:06 | Open: explorador por columnas, con miniatura del proyecto, tamaño y fechas |

### 25:28–28:51 · Voces con Flex
En `flex.md`: flujo de trabajo y explicación de ARA. En 25:37 dice que a las regiones se les puede cambiar el color; en este proyecto las guitarras son violetas. El LCD enseña compases 2/4, 3/4 y 4/4 y **la regla escribe el cambio de compás** bajo el número.

### 28:54–31:55 · Cierre, arranque y Live Loops
| Minuto | Qué pasa |
|---|---|
| 29:16–29:21 | Cierra y abre Logic: selector sin proyecto |
| 29:30 | Details de New Project: Use musical grid ✓, Tempo 120 y Tap, C major, 4/4, entrada y salida, 44,1 kHz, 25 fps, Spatial Audio *Off*, 5.1 (ITU 775) |
| 29:42–30:15 | Recent, Live Loops Grids (con descarga), Demo Projects, Project Templates (Hip Hop, Electronic, Songwriter, Orchestral, Multi-Track, Music for Picture), My Templates vacío. *Yo solo uso Nuevo proyecto y Recientes* |
| 30:32–30:37 | New Project ▸ Live Loops: rejilla con dos pistas y el Loop Browser abierto (Instrument, Genre, Descriptors; 14 460 loops; los que faltan, apagados y con flecha) |
| 30:50 | Doble clic en el selector también funciona |
| 30:53–31:04 | Graba en una celda |
| 31:11 | Mixer bajo la rejilla |
| 31:33–31:46 | Escribe 5 directamente en el número de pistas. *Creating tracks… 1 of 5*. Los números saltan (1, 23, 45…) porque cada kit lleva 21 subpistas dentro. Con todo, el editor ofrece Piano Roll, Score, **Step Sequencer** y Session Player |

## v3 (1:07) · Mixer
| Minuto | Qué pasa |
|---|---|
| 0:04 | Mixer abierto con la Library delante; al faltar ancho, los filtros por tipo se esconden |
| 0:08–0:12 | Arrastra el borde superior para achicarlo |
| 0:17–0:22 | Al ser bajo, **recorta por abajo** y se desplaza en vertical con la rueda. Al cerrar la Library vuelven los filtros: Audio, Inst, Aux, Bus, Input, Output, Master/VCA, MIDI |
| 0:27 | Output ▸ Bus ▸: los 32 primeros sueltos y el resto en grupos (33–64, 65–96… 225–256) |
| 0:38–0:44 | Seleccionar una cabecera selecciona su canal, y al revés. Ayuda *Channel name* (?) |
| 0:52 | *Aquí cada cosa tiene su propio canal; no es como FL Studio, que mandas varias a uno* |
| 1:02 | Cierra el Mixer |

## Correcciones a `videos-logic11.md`
1. **El clic derecho en una región sí sale** (v1 6:28).
2. «Sacar» es *Move*, no *Bounce*: sus opciones son empujar, deslizar y girar.
3. *Notifications* esconde el aviso de suspender Flex Pitch.
4. Los tramos estirados de Flex Time **se quedan** blancos o grises al soltar, no solo al arrastrar.
