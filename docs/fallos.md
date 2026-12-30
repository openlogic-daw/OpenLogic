# Fallos encontrados y sus causas

Historial de fallos, del 25 al 29-12-2026: qué pasaba, por qué y cómo se arregló. **Lo que sigue abierto está en `resumen-cambios.md` y `pendientes.md`.**

## Interfaz sin pulir: cabezal, arrastre y vista (30-12-2026)
Lo enseñó el usuario en su pantalla. Todo compilado y visto con copias de *Paper Moons*.

| Fallo | Causa y arreglo |
|---|---|
| **El cabezal se quedaba clavado** con la canción sonando: el LCD iba por el compás 147 y la línea por el 109 | Un clic en la regla para el audio y pide el salto. Si el salto llegaba durante el fundido de parada, `TransportFSM` lo descartaba y `_pending_locate_request` no se apagaba nunca. Ahora espera a que pare. Además, si nadie contesta en 1 s, el cabezal sigue solo; y grabando no espera respuesta. 40 paradas con salto seguidas: 0 fallos |
| **Play con el cabezal fuera de la vista** | Catch no se encendía. Ahora se enciende al reproducir y al mover el cabezal, y se apaga al desplazar la vista a mano. Se cambia en Settings ▸ General ▸ Catch |
| **Al mover una región, la original parecía no moverse** | Se quedaba a pleno color. Medido en Logic 13 (captura 54): la original y la que se mueve, las dos al 50 % sobre la pista (`TimeAxisViewItem::logic_fade`) |
| Zoom con una región agarrada: la de audio volvía a su sitio y se separaba del ratón; la original y las líneas no se reescalaban | Se movía sumando píxeles. Ahora, en tiempo (`RegionMotionDrag::zoomed`) |
| La vista se desplazaba y lo arrastrado se quedaba atrás hasta mover el ratón | `Editor::logic_drag_follows` |
| El control de zoom saltaba de compás | Conservaba los píxeles. Ahora no se mueve el cabezal o, si no se ve, el centro (`EditingContext::logic_zoom_anchor`) |
| Undo cambiaba el zoom y la posición de la vista | `SelectionMemento` los guardaba, herencia de Ardour. Ya no |
| Pulsar una pista que asoma por abajo la mandaba arriba del todo | Un `<` que debía ser `<=` en `ensure_time_axis_view_is_visible` |
| Mover rápido una cabecera dejaba la pista atrás | Solo avanzaba una fila por movimiento (`Editor::maybe_move_tracks`) |

### El `.exe` llevaba el icono de Logic Pro
**También la 0.6.0 publicada.** `OpenLogic.ico` se cambió el 29-12, pero waf no mira lo que hay dentro de un `.rc` y siguió usando el recurso compilado antes. Ahora depende del `.ico` (`gtk2_ardour/wscript`), y `empaquetar.py` no sigue si el programa no lleva el icono bueno.

### Zoom, de 65 a 114 fps
Medido con *Paper Moons* (15 pistas); trabajo por paso, de 11,2 a 5,7 ms. Casi todo eran las notas MIDI:
- `Item::set_bbox_dirty` avisaba a los de arriba el doble de veces por cada nivel; ahora, una.
- Cada nota pedía su repintado. Ahora se pide uno para todo (`freeze_queue_draw` en `visual_changer`).
- Con otro zoom solo se mueven los bordes de las notas; su tiempo ya está calculado (`MidiView::logic_zoom_notes`).
- Un borde del mismo color que el relleno no se dibuja (`Rectangle::render`).

En vertical, entre 106 y 137 fps según la prueba; antes de los cambios, 138. Elegir una pista cuesta lo mismo que antes, unos 25 ms: solo se quitó un panel de Ardour que nadie veía (8 % menos).

Para volver a mirarlo: `herramientas/perfil/muestrea.py PID SEGUNDOS SALIDA.json` y `nombra.py SALIDA.json 60`. Para medir los fps, `OPENLOGIC_MEASURE` y crear un archivo con el mismo nombre y `.go`.

## Los doce primeros (25-12-2026)
Todos tienen corrección compilada.

| # | Fallo | Estado |
|---|---|---|
| 1 | La tecla `Y` activaba el modo Grid de Ardour y estropeaba el ratón: las regiones no respondían y arrastrar cambiaba el tempo | Arreglado y visto. `Y` es Smart Controls |
| 2 | Un punto de automatización no se movía en vertical recta | Sin volver a mirar |
| 3 | Arrastrar el tramo entre dos puntos dibujaba una selección | Sin volver a mirar |
| 4 | Tras un cierre inesperado no reaparecía la carpeta de tomas ni se dibujaba la nota en Tracks | Sin volver a mirar |
| 5 | Al grabar encima, el Piano Roll seguía en la región antigua y Event mostraba las tapadas | Sin volver a mirar |
| 6 | Faltaban Settings (`Ctrl ,`) y Key Commands en los menús | Arreglado y visto |
| 7 | El menú de una zona vacía de pista era el de Ardour | Arreglado y visto |
| 8 | Menú de Audio FX sin recientes, categorías ni fabricantes | Arreglado y visto |
| 9 | Diálogos de Ardour con ventana de Windows | Vistos salir y Musical Typing; falta el de recuperar tras un cierre |
| 10 | Smart Controls pedía un plug-in aunque ya hubiera uno | Sin volver a mirar |
| 11 | Regiones grabadas con nombres como `Take6_Inst 1-4.1` | Sin volver a mirar |
| 12 | Teclas heredadas de Ardour (`0`, `9`, `1`, `2`, `8`, `J`) que hacían cosas ocultas | Sin volver a mirar |

## Prueba de lo programado de Logic 13 (27-12-2026)
- **COFFEEPUN dejaba la pista muda al abrir un proyecto: arreglado y visto el 27-12-2026.** Se perdía la petición de reinicio que el plug-in hace mientras carga su estado (`vst3_plugin.cc`).
- Separate MIDI Events carga un instrumento por altura: con Serum 2, unos segundos. Ahora se ve el progreso.

**Encontrados y arreglados**
| Fallo | Arreglo | Probado |
|---|---|---|
| **El proyecto no se podía volver a abrir** tras cambiar el modo o el pan de un envío | Un dato se guardaba con un espacio en el nombre (`own pan`). Ahora `own-pan`, y `GUIObjectState::attribute` limpia cualquier nombre | Sí, guardando y reabriendo |
| Al crear un bus se perdía la pista elegida | `Buses::making`, `Editor::add_stripables` | Sí |
| `Ctrl A` no elegía nada si la pista elegida estaba vacía | `Editor::select_all_objects` usa todas las pistas | Sí |
| El botón de encendido del envío a veces abría el menú | La zona se calcula al pulsar | Sí |
| Ventana en blanco al abrir Smart Tempo | Era un aviso de Ardour sobre el análisis; borrado | Compilado, no vuelto a mirar |
| Smart Tempo daba 175,8 BPM a una región en silencio | Mide antes si hay sonido | Compilado, no vuelto a mirar |
| La cabecera de la pista decía Latch estando en Trim | `curve_state` | Compilado, no vuelto a mirar |

## Lo que mostró el usuario en pantalla (26-12-2026)
| Queja | Causa y arreglo | Probado |
|---|---|---|
| Cierre al estirar una nota y moverse a la izquierda | El arrastre seguía usando una nota que ya no existía (`logic_piano_roll_edit.cc`) | Sí |
| La línea de reproducción salta | Se pegaba a la rejilla y esperaba al motor. Ahora sigue al cursor (`Editor::logic_drag_playhead`) y el LCD también | Sí, en la regla de Tracks y del Piano Roll. |
| Glissando del teclado del Piano Roll | Cada tecla suena al pasar | Visto; el sonido no se ha oído |
| Los plug-ins tardan y se animan | Animaciones de Windows apagadas en todas las ventanas | COFFEEPUN, menos de 1 s |
| Botones al pasar por un efecto, y arrastrarlo | `SlotPlugin`, `drag_fx`, `drop_fx` en `logic_strip_edit.cc` | Sí. Sin probar: reemplazar con las flechas |
| Stop/Start al cambiar de dispositivo | El audio se para y vuelve solo desde Settings ▸ Audio. Si el nuevo no arranca, vuelve al anterior | Sí: driver, salida y búfer. Sin probar: que falle el nuevo |
| Al cambiar de dispositivo, las pistas perdían su entrada | Ardour recuerda las conexiones por dispositivo. En uno nuevo se copian las del anterior (`Port::reconnect`) | Sí |
| Cierre al arrancar si el ratón se movía antes de cargar el proyecto | `Editor::motion_handler` | Sí |
| Cierre al ver Flex Pitch de una voz sin editar (29-12-2026) | La curva pedía el vibrato a las notas guardadas de la región, que no existen hasta la primera edición (`FlexView::paint_curve`) | Sí, con la misma acapella: 519 notas, editar, reproducir, deshacer y todos los modos |

## Proyectos de Logic, Flex y Mixer (29-12-2026)
Arreglados y probados.

| Fallo | Causa y arreglo |
|---|---|
| COFFEE The Pun no aparecía al importar de Logic, y al exportar llegaba con los valores de fábrica | Otro nombre (`x64`), otro identificador dentro de su estado y una ficha de formato antiguo. Ahora se traducen los tres |
| Flex sonaba roto en Logic al abrir lo exportado | Los controles del modo iban a cero, que en Flex Pitch baja los formantes 24 semitonos. Ahora se escriben todos |
| Los marcadores de Flex caían hasta 6 muestras fuera de sitio | Se redondeaba a ticks de Ardour. Ahora la conversión es exacta |
| Lo exportado salía siempre en Do mayor | No se escribía la tonalidad |
| Undo no deshacía mover una pista | Ahora sí |
| `Overload Protection Only` subía el volumen a 0 dB en Bounce y Export | No se copiaba esa opción (`ExportFormatSpecification`) |

Sin explicar: un cierre dentro de `libwinpthread` al salir, visto una vez.

## Encontrado y arreglado al probar (26-12-2026)
- **Se perdían datos al guardar desde el aviso de cierre** y en las copias automáticas: modo Flex de las pistas, tonalidad, iconos y Varispeed. Fallo de origen de Ardour. Ahora van en todos los guardados (`ARDOUR_UI::add_gui_state`).
- La ventana crecía 31 px hacia arriba en cada arranque.
- `Loop On/Off` encendía Cycle en vez de repetir la región.
- `Bounce in Place` usaba la ventana de Ardour y no ponía el resultado en el proyecto (`logic_bounce_place.cc`).
- Faltaban rayas separadoras en el menú de región.
- Pincel y Step Sequencer se saltaban celdas al arrastrar rápido (compilado, no vuelto a probar).
- Categorías de Audio FX con nombres internos; ahora los de Logic (compilado, no vuelto a mirar).
- Abrir, importar y guardar usan la ventana de archivos de Windows (desde el 27-12-2026; antes, el Finder de WacOS).
- MusicXML y Final Cut creaban las pistas en orden inverso (compilado, no vuelto a probar).

- Exportar una región MIDI a un archivo que no se podía crear cerraba el programa.
- Un desplazamiento menor de un píxel congelaba el movimiento de Tracks hasta el siguiente dibujo.
- La caja para escribir el tempo salía en la esquina de la ventana y no junto al LCD.

## Ventanas pasadas a Logic (26-12-2026)
Las de Ardour se borraron del código; lista en `docs/ardour-cambios.md`.
- **Probadas:** Create New Track, MIDI Transform, Transpose, Normalize, Pitch Shift, Remove Silence, Repeat Regions, exportar región (MIDI y audio) y todas las pistas, Save As, aviso de salir, Plug-in Manager, menú de la regla, caja del tempo, insertar silencio entre localizadores.
- **Sin probar:** hojas Insert Time y Cut Time, Save A Copy As, Save as Template, editar marcador, Clean Up, y las ventanas de tempo, nota, comentarios y About.
- `Open Movie` ya no necesita el servidor de vídeo de Ardour, y los submenús `More` ya no existen (visto el 27-12-2026).
