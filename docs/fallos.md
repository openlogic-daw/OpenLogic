# Fallos conocidos

Encontrados el 25-12-2026. Compilado y probado en el programa real el **26-12-2026**.

| Fallo | Estado |
|---|---|
| 1 (tecla Y), 6 (Settings y `Ctrl ,`), 7 (menú de zona vacía), 8 (menú de Audio FX) | **Arreglados y vistos** |
| 9 (ventanas de Windows) | Vistos salir y Musical Typing. Falta ver el aviso de recuperar tras un cierre inesperado |
| 2, 3, 4, 5, 10, 11, 12 | Corrección compilada, **sin probar** |

## Prueba de lo programado de Logic 13 (27-12-2026)
**Sin arreglar**
- **COFFEEPUN deja la pista muda al abrir un proyecto.** Apagarlo y encenderlo lo arregla hasta la próxima vez. Visto dos veces en Inst 3 de una copia de `Prueba VST`; un Bounce hecho así sale en silencio. Causa sin averiguar.
- Separate MIDI Events carga un instrumento por altura: con Serum 2 y cuatro alturas, unos 5 s sin responder.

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

Sin explicar: un cierre dentro de `libwinpthread` al salir, visto una vez.

## Encontrado y arreglado al probar (26-12-2026)
- **Se perdían datos al guardar desde el aviso de cierre** y en las copias automáticas: modo Flex de las pistas, tonalidad, iconos y Varispeed. Fallo de origen de Ardour. Ahora van en todos los guardados (`ARDOUR_UI::add_gui_state`).
- La ventana crecía 31 px hacia arriba en cada arranque.
- `Loop On/Off` encendía Cycle en vez de repetir la región.
- `Bounce in Place` usaba la ventana de Ardour y no ponía el resultado en el proyecto (`logic_bounce_place.cc`).
- Faltaban rayas separadoras en el menú de región.
- Pincel y Step Sequencer se saltaban celdas al arrastrar rápido (compilado, no vuelto a probar).
- Categorías de Audio FX con nombres internos; ahora los de Logic (compilado, no vuelto a mirar).
- Abrir, importar y guardar usan el Finder de WacOS (probados abrir, cancelar, importar y Bounce; sin probar elegir carpeta y varios archivos a la vez).
- MusicXML y Final Cut creaban las pistas en orden inverso (compilado, no vuelto a probar).

- Exportar una región MIDI a un archivo que no se podía crear cerraba el programa.
- Un desplazamiento menor de un píxel congelaba el movimiento de Tracks hasta el siguiente dibujo.
- La caja para escribir el tempo salía en la esquina de la ventana y no junto al LCD.

## Graves
1. **La tecla Y estropea el ratón.** En Logic abre la Library; aquí activa el modo Grid de Ardour (`ardour.keys.in:215`, `set-mouse-mode-grid`). Desde ahí:
   - las regiones no responden a los clics;
   - arrastrar en las pistas cambia el tempo (pasó de 120 a 72);
   - la barra sigue mostrando Pointer Tool, y elegirlo no lo arregla;
   - el modo sigue en un proyecto nuevo y al reabrir, y Deshacer puede traerlo de vuelta.
   - Salida: elegir Pencil Tool y después Pointer Tool.

## Medianos
2. **Punto de automatización:** en vertical recta no se mueve; en diagonal, sí. Causa sin averiguar.
3. **Tramo entre dos puntos:** arrastrarlo dibuja una selección en vez de mover la línea.
4. **Tomas tras un cierre inesperado:** al recuperar el proyecto no reaparece la carpeta de tomas, y la región no dibuja su nota en Tracks, aunque el Piano Roll sí la muestra. Guardando y abriendo con normalidad las tomas se conservan. Visto una vez.
5. **Grabar encima:** el Piano Roll se queda en el resto de la región antigua y no pasa a lo recién grabado. La lista Event muestra regiones tapadas por otras.

## Menores
6. Faltan Settings y Key Commands en los menús (el nombre OpenLogic ya no está en la barra). Alt K y Ctrl , tampoco abren nada.
7. Menú contextual de una zona vacía de pista: es el de Ardour (Play, Select, Nudge).
8. (Arreglado) Menú de Audio FX: últimos cinco, categorías de Logic, fabricantes y Plug-in Manager.
9. Diálogos de Ardour con ventana de Windows: salir, recuperar tras un cierre y teclado virtual, que además tapa las pistas.
10. Smart Controls dice "Insert a plug-in to control it here" aunque hay instrumento y EQ.
11. Regiones grabadas con nombres como "Take6_Inst 1-4.1".
12. Otras teclas sueltas heredadas de Ardour que hacen cosas ocultas (leído en `ardour.keys.in`, sin probar): 0 y 9 cambian el tempo, 1 el modo de edición, 2 el punto de edición, 8 el punch, J recorta.

## Sin probar
- **Flex con una voz real.** Se probó con una melodía sintética; tampoco se probaron Slicing, Rhythmic, Polyphonic, Speed ni Tempophone.
- Importar AAF; canales y sonidos de Multi-timbral; guardar y borrar en la Library; My Info; acción de arranque; panel de progreso; efecto sonoro de Varispeed; Bounce in Place en Selected Track.
- VST: probados COFFEEPUN, LA-2A y Serum (abren y procesan sonido). COFFEEPUN calla al reabrir el proyecto; ver arriba. El resto solo se escaneó. Sin probar: `Add VST Folder…`, `Full Reset & Rescan`, `Change Instrument…` y que uno colgado se salte a los 60 s.
- OTT.dll, Serum.dll, Xpand!2.dll, dblue_Crusher.dll y dblue_TapeStop.dll no cargan en el escáner (VST2, probablemente de 32 bits). De Serum y OTT hay versión VST3, que sí carga.
- Botón Level Overview, rebote en Browser y loops, brillo al pulsar, y soltar archivos desde el Explorador real.

## Ventanas pasadas a Logic (26-12-2026)
Las de Ardour se borraron del código; lista en `docs/ardour-cambios.md`.
- **Probadas:** Create New Track, MIDI Transform, Transpose, Normalize, Pitch Shift, Remove Silence, Repeat Regions, exportar región (MIDI y audio) y todas las pistas, Save As, aviso de salir, Plug-in Manager, menú de la regla, caja del tempo, insertar silencio entre localizadores.
- **Sin probar:** hojas Insert Time y Cut Time, Save A Copy As, Save as Template, editar marcador, Clean Up, y las ventanas de tempo, nota, comentarios y About.
- `Open Movie` necesita el servidor de vídeo de Ardour, que es un programa externo.
- Los submenús `More` siguen teniendo las órdenes de Ardour: algunas funciones solo están ahí.
