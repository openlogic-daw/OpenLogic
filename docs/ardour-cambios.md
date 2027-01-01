# Cambios hechos sobre Ardour 9.11

Código en `ardour/`, rama `main`. Se compila con `compilar.ps1`.
Cada zona de la pantalla es un widget propio, dibujado con cairo en las coordenadas de la maqueta:

| Archivo (`ardour/gtk2_ardour/`) | Zona |
|---|---|
| `logic_widgets`, `logic_icons_data.h` | Piezas comunes, texto, perillas e iconos |
| `logic_window` | Barra superior: botones de ventana, menús y título |
| `logic_bar` | Barra de control y LCD |
| `logic_tracks` | Barra de pistas, regla, pistas globales y cabeceras |
| `logic_region` | Regiones, fondo de las pistas y líneas de compás |
| `logic_strip` | Tira de canal (inspector y mezclador) y panel del mezclador |
| `logic_panels` | Inspector, panel de editores y Smart Controls |
| `logic_editors` | Piano Roll, Step Sequencer, Score y Smart Tempo |
| `logic_lane` | Carril Automation/MIDI y Collapse Mode del Piano Roll |
| `logic_library_apple` | Biblioteca de sonidos de Logic: paquetes, etiquetas, AAC y tempo de los loops |
| `logic_stacks` | Track Stacks: Summing y Folder |
| `logic_takes` | Carpeta de tomas y Quick Swipe Comping |
| `logic_loops` | Rejilla de Live Loops |
| `logic_browser` | Browser (izquierda) y panel derecho: List Editors, Note Pad y Project Files |
| `logic_plugins` | Marco de las ventanas de plugins, controles genéricos y Channel EQ |
| `logic_dialogs` | Create New Track, Track Stack, Bounce y avisos |
| `editor_openlogic.cc` | Lógica que une todo con el editor de Ardour |

Los controles de Ardour a los que sustituyen siguen existiendo sin mostrarse: menús y diálogos salen de ellos.

## Identidad
- Programa `OpenLogic`, con icono y pantalla de inicio propios.
- La configuración se guarda aparte, en `%LOCALAPPDATA%\OpenLogic9`: no toca la de un Ardour instalado.

## Aspecto
- Tema `openlogic` (`themes/openlogic-openlogic.colors`), con los colores medidos en `docs/paleta-logic13.json`. Los propios empiezan por `logic:`.
- Letra SF Pro Text si está instalada; si no, Segoe UI.
- Menús de cristal (`logic_glass.cc`): sustituyen el dibujo de todos los menús. Copian la pantalla al abrirse, así que el fondo no se mueve si algo cambia detrás.
- Barra de menús y menús de pista y región como en Logic (`logic_menu.cc`). Los submenús `More` con las órdenes de Ardour ya no existen.
- Diálogos New Tracks, Bounce y Track Stack propios (`logic_dialogs.cc`).
- Sync, Shuttle, Panic, ir al final y reproducir rango salen de la barra; las acciones siguen existiendo.

## Mecánicas
| Tecla | Acción |
|---|---|
| `Alt+M` | Mostrar u ocultar la barra de menús |
| `X` | Mixer en el panel inferior |
| `E` | Editores en el panel inferior |
| `I` / `D` | Inspector / List Editors |
| `B` / `O` / `Ctrl+Alt+P` | Browser / Project Files / Note Pad |
| `Alt+P` / `Ctrl+,` | Project Settings / Settings |
| `F` / `P` | Flex / Piano Roll |
| `Shift+Y` | Library |
| `Alt+B` | Rejilla de Live Loops |
| `Ctrl+Shift+D` / `Ctrl+Shift+U` | Crear / deshacer Track Stack |
| `Ctrl+F` / `Alt+Q` | Carpeta de tomas / Quick Swipe Comping |
| `L` | Loop de la región |
| `V` | Ocultar o mostrar todas las ventanas de plugins |
| `T` y letra | Menú de herramientas: T puntero, P lápiz, I tijeras, R marquee, X flex, U automatización |
| `C` | Ciclo; si no hay ninguno, crea compases 1 a 5 |
| `U` | Ciclo según la selección, redondeado a compases |
| `Z` | Zoom a la selección y vuelta atrás |
| `G` / `Y` | Pistas globales / Smart Controls |
| `M` / `S` | Mute de regiones / solo de pista |
| `R` / `K` / `Shift+K` | Grabar / metrónomo / grabar con cuenta previa |
| `Ctrl+J` / `Ctrl+R` | Unir regiones de todas las pistas / repetir |
| `J` / `Alt+X` | Unir por pista / Remove Silence |
| `Shift+R` | Flashback Capture |
| `Shift+I` / `Shift+P` / `Shift+M` | Invertir selección / misma posición / elegir silenciadas |
| `Ctrl+Shift+R` / `X` / `I` | Repetir / cortar la sección del ciclo / insertar silencio |
| `Q` | Cuantizar |
| `Alt+←` / `Alt+→` | Nudge |
| `A` | Mostrar u ocultar la automatización |
| `Ctrl+Alt+A` / `S` / `X` | Pista de audio / instrumento / MIDI externa |
| `Ctrl+Alt+Shift+D` | Duplicar pista con su contenido |
| `Shift+Enter` / `Shift+N` | Renombrar pista / región |
| `Ctrl+Supr` | Borrar pista |
| `Alt+T` | Dividir en el cabezal |
| `Ctrl+Shift+S` / `Ctrl+Shift+Z` | Guardar como / rehacer |

El resto está en `ardour/gtk2_ardour/ardour.keys.in`, bloque de OpenLogic.

- Modo de arrastre (barra de pistas): Overlap, No Overlap y X-Fade. Los recortes van en el mismo paso de deshacer que el arrastre.
- Loop en el inspector: repite la región hasta la siguiente, u ocho compases; al quitarlo borra esas copias. Las copias, también las MIDI, usan el contenido de la original.
- Iconos: los nuevos están en `maqueta/iconos.js` y en `logic_icons_data.h`. **No volver a generar el segundo con `herramientas/iconos.mjs`:** borra los que solo están allí (organo, cuerdas, viento, disco, altavoz, estrella) y escribe números como `2f`, que no compilan.

## Cómo funciona cada función nueva
- **Summing Stack:** un bus por el que pasan las subpistas. **Folder Stack:** un bus sin señal cuyos Mute, Solo y Volume mueven un VCA oculto.
- **Tomas:** cada toma es una playlist de la pista y el comp es la playlist activa. Al parar una grabación que pisa material, las pasadas se separan solas en tomas.
- **Automatización:** la curva se dibuja encima de las regiones y la cabecera muestra modo, parámetro y valor. Se elige otro parámetro en su menú. Las pistas bajas crecen a 64 px mientras se ve y vuelven a su altura.
- **Channel EQ:** un clic en el hueco EQ inserta el EQ y lo abre. Es el a-EQ de Ardour ampliado: ocho bandas, con cortes de graves y agudos, y espectro con el botón Analyzer.
- **Stereo Out:** solo aparece en el Mixer y el Inspector, no entre las pistas.
- **Screensets (1–9):** guardan qué paneles se ven, mientras el programa esté abierto.
- **Step Sequencer:** escribe en una región MIDI normal, marcada como patrón en el estado del proyecto.
- **Smart Tempo:** clic derecho en el tempo del LCD, Keep o Adapt. Adapt cambia el tempo del proyecto con lo que se acaba de grabar.
- **Live Loops:** usa las celdas (triggers) de Ardour, 16 escenas.
- **Bounce:** `Overload Protection Only` solo baja el nivel; `On` también lo sube hasta 0 dB. Cambios pequeños en `libs/ardour` (`simple_export`, `export_format_specification`, `export_graph_builder`).
- **Arrastrar regiones** (`verbose_cursor.cc`, `editor_drag.cc`): etiqueta `Move Region:` / `Copy Region:` con posición, diferencia, duración y pista; una línea en cada extremo; el original se queda en su sitio, sin onda, hasta soltar. Recortar muestra `Change Length:` y los fundidos `Fade`.
- **Create New Track** (`logic_create.cc`): cuatro tarjetas con variantes y `Details`. Las teclas numéricas cambian la cantidad.
- **Session Players:** versión propia y sencilla. Crea ocho compases de notas MIDI editables a partir de la pista de acordes (o Do–La m–Fa–Sol) con 4 estilos de batería, 4 de bajo y 7 de teclado. No es el motor de Apple ni incluye sus sonidos.
- **Choose a Project** (`logic_chooser.cc`): New Project, Recent y plantillas. `Details` muestra rejilla musical, tempo (con `Tap Tempo`), tonalidad, compás y fotogramas; con el audio en marcha, también los dispositivos. `Name` y `Location` son propios: Ardour guarda en disco desde el principio y Logic los pide al guardar.
- **Proyecto nuevo:** `Snap` empieza encendido y `Empty Project` abre Create New Track. El audio arranca solo con los últimos dispositivos; Settings ▸ Audio solo sale si fallan o la primera vez.
- **Cambios sin guardar:** aviso al estilo de macOS (`ask_buttons` en `logic_dialogs.cc`). `Don’t Save` en un proyecto sin nombre lo manda a la Papelera de Windows, no lo borra.
- **Diálogos de nombre** (`libs/widgets/prompter.cc`): sin barra de título de Windows.

## Barra superior, fluidez y ancla (25-12-2026, compilado)
- **LCD:** empieza en la vista reducida de Logic; la completa es `Custom`, en su flecha. La elección no se guarda entre sesiones.
- **Barra superior:** botones de Windows (minimizar, maximizar y cerrar) en el extremo derecho, con el título del proyecto justo antes y menús solo con `Alt+M`. Con cambios sin guardar, un asterisco delante del título. Pedido por el usuario el 31-12-2026 en lugar de las luces de macOS; todas las ventanas usan el mismo dibujo (`window_button`).
- **Low Latency** sale de la barra; sigue en los menús.
- **Menús y avisos:** ver `animaciones.md`.
- **Pantalla de carga** (`splash.cc`): ver `pantalla-de-carga.md`.
- **Fluidez:** iconos y textos se preparan una vez y se reutilizan (`logic_widgets.cc`); Live Loops y el EQ solo se repintan si algo cambia; el medidor de cada pista repinta su trozo; cabezal, LCD, metrónomo y desplazamiento van una vez por fotograma de la pantalla (`Timers::smooth_connect`). El lienzo recorre sus objetos una vez por dibujo, no dos. Medido después: ver «Ventanas de Ardour borradas y fluidez a 144 Hz».
- **Panorama** (`logic_pan.cc`): la misma perilla en el Mixer y las cabeceras. Clic derecho, `Stereo Pan` o `Balance`; un extremo cambia el ancho; `Ctrl` clic invierte y el arco sale naranja.
- **Ancla:** fila `Anchor` bajo la onda, en el editor de audio. Es la *sync position* de Ardour, y es lo que se ajusta a la rejilla. Doble clic la quita.
- **Archivos nuevos:** `logic_bounce`, `logic_capture`, `logic_chooser`, `logic_pan`, `logic_project_settings`, `logic_sampler`, `logic_silence` y `editor_logic_edit`. Ningún archivo propio pasa de 1000 líneas.

## Limpieza de Ardour (26-12-2026, compilada)
- **Fuera:** 1248 archivos, unas 405 000 líneas. Motores de audio de Linux y Mac, ventanas X11 y Quartz, programas de consola (`headless`, `luasession`, `session_utils`), pruebas, `doc`, `tools` salvo `autowaf.py` y `fmt-bindings`, proyectos de MSVC, temas e iconos de Ardour, guiones de Lua que no se instalaban, y código que nada usaba.
- **Solo Windows:** en 407 archivos se quitaron las ramas de Mac, Linux y MSVC y los bloques `#if 0`. El preprocesador da el mismo resultado antes y después. Esta copia ya no compila en otros sistemas.
- **Se queda:** superficies de control MIDI, traducciones, el motor `dummy` y las bibliotecas de terceros que se compilan.
- **Recuperar un archivo:** `git checkout HEAD -- <ruta>`.
- **Más ligeros:** List Editors, los Track Stacks cerrados y las tomas ya no rehacen su contenido en cada dibujo o consulta.

## Lo que faltaba de los videos (26-12-2026)
- **Library** (`logic_library`): tecla `⇧Y` (`Y` es Smart Controls, como en Logic 13). Patches con los efectos de Ardour, instrumentos y sus presets, SoundFonts de `<config>/soundfonts` y patches guardados en `<config>/patches`. No trae sonidos de Apple.
- **Settings** (`logic_settings`): las 11 pestañas. Solo hay opciones que hacen algo; Score no tiene ninguna. Ya no existe *More Settings…*. El modo de grabación al solapar se guarda en el proyecto, no en el programa.
- **Varispeed**, **Step Sequencer** y herramientas del **Piano Roll** (`logic_note_tools`).
- **Menú de región** en el orden de Logic, con las cinco últimas órdenes arriba. **Audio FX** empieza por los cinco últimos plug-ins.
- **VST**: se buscan solos al arrancar (`discover-plugins-on-start` activo; solo se escanean los nuevos o cambiados, con límite de 60 s cada uno). Además de las carpetas elegidas se miran `VSTPlugins`, `Steinberg\VSTPlugins`, `Common Files\VST2` y `Common Files\Steinberg\VST2`. La ranura Instrument tiene su propio menú, por fabricante, y Audio FX ya no mezcla instrumentos. `Plug-in Manager…` (`logic_plugin_manager.cc`) sustituye en los menús a los dos gestores de Ardour.
- **Exportar proyectos de Logic Pro** (`logic_project_export`, `logic_project_write`, `logic_project_seed.h`): ver `formato-logicx.md`. `VST3Plugin::load_parts` y `save_parts` leen y escriben solo el estado del plug-in, sin el resto del preset.
- **Importar proyectos de Logic Pro** (`logic_project_file`, `logic_project_import`): ver `formato-logicx.md`. Un plug-in que falta tiene su ranura gris en el Mixer (`UnknownProcessor`, `logic_strip`); antes no se veía. El servidor MCP actualiza el mapa de tempo en cada llamada: antes daba mal los samples fuera de 120 BPM.
- **Importar** (`logic_import`): MusicXML (`.mxl` también) y Final Cut Pro XML, tanto `.fcpxml` como el antiguo `xmeml`. De los vídeos cuyo sonido no se puede leer, avisa. **AAF** abre un proyecto nuevo, con el lector de Ardour.
- **Crear pistas:** Multi-timbral (un instrumento, un canal por pista) y panel *Creating tracks… 1 of 5*.
- **Aspecto Logic 11:** *Settings ▸ View ▸ Appearance*. Barra gris clara con LCD oscuro, Library a la izquierda y Browser a la derecha. Desde el 26-12-2026 cambia toda la ventana; ver abajo.
- **Compilación más rápida:** cabecera precompilada (`logic_pch.h` y `tools/logic_pch.py`). No editar cabeceras mientras compila: `#pragma once` deja de reconocerlas y salen cientos de errores falsos.

## Sin ventanas de Ardour y aspecto Logic 11 completo (26-12-2026)
- **Audio y MIDI** se cambian en *Settings*. La ventana Audio/MIDI Setup de Ardour sigue existiendo por dentro (`EngineControl::logic_*`), pero nunca se muestra: hace el trabajo de parar y arrancar.
- **Key Commands** (`logic_key_commands.cc`): buscar, *Learn by Key Label* y *Delete Assignment*. Los nombres repetidos sin tecla salen una vez.
- **Metronome y Sync** en Project Settings. Los avisos de Ardour (`ArdourMessageDialog`) salen como alertas de Logic.
- **Abrir, guardar y elegir carpeta:** la ventana de archivos de Windows, desde `Logic::ask_files` (`logic_import.cc`). El Finder de WacOS se quitó el 27-12-2026: lo pidió el usuario, y su licencia no deja redistribuirlo. Importar pone el archivo en la línea de reproducción, en la pista elegida si es de su tipo.
- **Menú de entrada y salida** de un canal: `No Input`, `Input 1`, y `Stereo Input` o `Mono Input`. Sin puertos ni Routing Grid.
- **Aspecto Logic 11** (`Skin` en `logic_draw.cc`): los dibujos piden su color de siempre y `skinned` lo traduce; cada `Widget` dice con `skin ()` si se traduce. Menús planos 0x323534 con elegido 0x1464cf, sin vidrio. Los colores del tema pasan por `logic_look_color` (`ui_config.cc`).
- **Botón Tuner** quitado: abría el analizador de Ardour. Falta un afinador propio.

## Ventanas de Ardour borradas y fluidez a 144 Hz (26-12-2026)
- **Borradas del código, con sus acciones, menús y teclas:** Add Tracks/Busses, exportar (toda la familia), Preferences y Session Properties, Key Bindings, Plugin Manager, Locations, Recorder, Cue, Meterbridge, Audio/MIDI Connections, MIDI Tracer, analizadores, Lua, List Editor, Rhythm Ferret, Strip Silence, Normalize, Transpose, Transform, Time/Pitch FX, insertar y quitar tiempo, Save As, plantillas, metadatos, relojes y transporte grandes, colores, Varispeed e importar Pro Tools. Se recuperan con `git checkout HEAD -- <ruta>`.
- **En su lugar:** hojas de `logic_forms` y `logic_form_dialogs`, exportación en `logic_bounce.cc` y `add_route()` abre Create New Track, la única ventana de pistas nuevas.
- **Save As** cambia al proyecto nuevo sin preguntar si guardar antes.
- **Menú de la regla** (`popup_ruler_menu`): Create Marker, Create Arrangement Marker, Create Autopunch Area, Marker List y borrar. Se quitaron Cue, CD, Scene y los filtros de marcadores de Ardour.
- **Fluidez**, en fotogramas por segundo a 144 Hz con el proyecto de VST:

| | Antes | Ahora |
|---|---|---|
| Reproducir | 121,0 | 143,8 |
| Desplazar | 138,5 (solo 1 de cada 3 se movía) | 143,8 |
| Desplazar en vertical | 63,2 | 142,0 |
| Zoom | 52,5 | 143,5 |
| Reproducir y desplazar | 126,6 | 144,0 |

- **Qué lo arregló:** dibujo en memoria (`gtkmm2ext/painting`), textos guardados ya dibujados (`logic_draw.cc`), un solo búfer por fotograma del que se copia lo cambiado (`ydk/gdkwindow.c`), desplazamiento sin repintado inmediato (`gtkviewport.c`, `gtklayout.c`), capas transparentes del tamaño de su contenido (`canvas/container.cc`) y desplazamientos de menos de un píxel (`editing_context.cc`).
- **Medirlo:** arrancar con la variable `OPENLOGIC_MEASURE` apuntando a un archivo de texto; ver `logic_measure.cc`.

## Flex a la vista y fluidez (27-12-2026)
Con una voz de 12 s, Flex Pitch y su editor abiertos, en fps:

| | Antes | Ahora |
|---|---|---|
| Zoom | 74 | 143 |
| Reproducir | 137 | 144 |
| Reproducir y desplazar | 134 | 144 |

- `Flex::peaks` abría el archivo de picos una vez por nota; ahora lo lee una vez.
- El editor solo calcula la franja que se repinta (`strip ()` en `logic_flex_editor.cc`).
- Los picos falsos en cada cambio de nota eran de dibujo: Ardour devuelve 1 y −1 cuando un píxel no tiene datos.
- Bounce de prueba: solo cambian las notas editadas, sin chasquidos y con el mismo nivel.

## Los dos videos con voz (27-12-2026)
- **Archivos nuevos:** `logic_audio_file` (pestaña File), `logic_sound_library` y `logic_samples.h` (biblioteca y carpetas de sonidos), `logic_track_drop` (audio arrastrado a las pistas).
- **Opciones nuevas:** `logic_marquee_zones`, `logic_sample_folders` y `logic_browser_width`.
- `logic_drop.cc` lee los archivos que se arrastran desde Windows antes de soltarlos.
- Qué pidió y qué falta: `logic13-video-explicado.md`.

## Por arreglar, resuelto y visto en el programa (27-12-2026)
- **VST2 de 32 bits:** `libs/fst/vst32.c` (lado del programa) finge ser el plug-in y pasa todo a `openlogic-vst32.exe` (`vst32_host.cc`), un proceso por plug-in. La interfaz va con mensajes de ventana; el sonido, con memoria compartida y eventos. Si el plug-in se cae, calla y el programa sigue. Lo compila `herramientas/vst32.py` con el Visual C++ de 32 bits; sin él, avisa y sigue.
  - Medido suelto, con bloques de 512: 0,02 a 0,15 ms de media y 0,25 el peor, de 10,7 disponibles.
  - Los de 32 bits se escanean al final, para que gane el de 64 con la misma identidad, y tienen nombre propio en la lista negra, para que se vuelvan a probar.
- **Película:** `logic_movie_reader` (Media Foundation) y `logic_movie` (hilo, ventana y menús). Borrados el servidor de vídeo, xjadeo y las ventanas de transcodificar.
- **Menús:** sin submenús de Ardour. Nuevos en la cabecera: Freeze y Track Alternatives. Arrastrar una cabecera la mete o la saca de un Track Stack. Borrados también MIDI Channel Control, MIDNAM Selector y los menús de color, modo de nota y escala, que ya no se podían abrir.
- **Undo de Separate MIDI Events:** `SeparateCommand`, en `logic_menu_edit.cc`.
- **Salir mientras carga:** `ARDOUR_UI::finish` espera a que termine.
- **Salir tras abrir un menú:** los menús que se guardan (`fresh`, en `logic_menus.h`) retenían pistas y regiones hasta el final del programa. `Logic::project_closing` los vacía antes de cerrar el proyecto.
- **Cambiar de instrumento** ya no pregunta: borrada la ventana `Plugin Setup`. `Editor::plugin_setup` pone el nuevo en su sitio, en estéreo.
- **Cabecera de la pista Movie:** `Logic::MovieHead`. La ventana de la película sigue al cabezal desde `editor_canvas.cc`.
- **Plug-ins estrechos:** la ventana mide lo que el plug-in, y por debajo de 420 px la barra no lleva Copy ni Paste.
- **Nombre de las regiones:** solo el nombre, sin las marcas de Ardour (corchetes, ganancia, efectos).

## ASIO (27-12-2026)
- **PortAudio propio:** `herramientas/portaudio.sh` lo descarga y compila con el SDK de ASIO (licencia GPLv3) en `.terceros/portaudio`. Ya no se usan el de MSYS2 ni JACK. El SDK no va en el repositorio y no se incluye ningún controlador.
- **`portaudio-asio.patch`:** avisa cuando el controlador pide reabrirse o cambia el búfer en su panel, y deja abrir el panel con el audio en marcha.
- **De partida:** `EngineControl::logic_first_asio` pasa a ASIO una sola vez (`asio-offered` en la configuración); si no abre, se queda el que había. Los controladores salen en orden: ASIO, WASAPI y después MME y DirectSound.
- **Si no abre al arrancar:** sale Settings ▸ Audio; al cerrarlo, `logic_ask` reintenta y después prueba WASAPI. Si falla con el programa abierto, solo hay un aviso.
- **Reapertura:** `logic_watch_driver` mira cada 500 ms, con un máximo de 4 veces en 10 s.
- **Panel de FL Studio ASIO:** al cerrarse deja desactivada la ventana de debajo; `PortAudioIO::launch_control_app` la reactiva.

## Importar, Project Settings e icono local (28-12-2026)
- **`resampled_source.cc`:** tabla de filtros (Kaiser, 140 dB, plana hasta el 93 % del límite) en lugar de libsamplerate, que queda para frecuencias raras. Cada muestra depende solo de la entrada, así que se reparte entre todos los núcleos; usa AVX2 si lo hay.
- **`plugin_insert.cc`:** con una entrada mono, que el efecto acepte MIDI ya no impide repartirla a sus dos canales (`can_split`).
- **`ImportRun`** (`editor_audio_import.cc`): retiene los clics mientras importa y enseña el progreso solo si tarda.
- **Icono local** (sin uso desde el logo nuevo)**:** `.local/icono.png` no va en git. `herramientas/icono.py` lo pone en la carpeta del programa después de compilar. **Para repartir el programa: `compilar.ps1 -Publico`**, que deja el del repositorio.

## Servidor MCP ampliado (28-12-2026)
- **Puente:** `Remote` (`libs/ardour/remote.cc`) lleva cada orden del hilo del servidor al de la interfaz; `logic_remote.cc` la ejecuta. 23 herramientas nuevas: acciones, menús, diálogos, Flex, importar y exportar. Lista en `libs/surfaces/mcp_http/README.md`.
- **Diálogos:** `Sheet` y `Form` dejan leer y cambiar sus campos y pulsar sus botones. Al abrirse uno, quien dio la orden recibe `waitingFor`.
- **Fundido:** mientras un diálogo aparece o se va (`Sheet::fading`), las órdenes esperan; antes la pulsación se perdía.
- **Overload Protection Only:** el constructor de copia de `ExportFormatSpecification` no copiaba `only_reduce` y el audio se subía a 0 dB como con `On`. Corregido.
- **Bounce y Export:** `logic_bounce.cc` separa el trabajo de sus ventanas; las ventanas usan las mismas funciones.
- **Flex Pitch:** cuantizar y buscar la nota de la escala son funciones sueltas que usan el editor y el servidor.
- **Red:** solo escucha en `127.0.0.1` y rechaza las peticiones de páginas web.
- **`herramientas/control.py`** abre una copia de un proyecto con el servidor encendido.

## Flex, plug-ins y proyectos de Logic (29-12-2026)
- **Vibrato** (`Vibrato`, en `flex_dsp.cc`): multiplica lo que la voz se aparta de la nota y se apaga en la unión con otra pegada. `FlexAnalysis::vibrato` lo calcula para cada nota.
- **Notas detectadas:** `Note::end_before` y `loose_end` evitan que una nota se alargue dentro del silencio.
- **Mover una nota** estira también la anterior (`move_notes`, en `logic_flex_editor.cc`).
- **Ventana de plug-ins** (`logic_plugins`): cabecera de dos filas. Side Chain entra por un envío; Undo y Redo son de cada ventana.
- **Flex en `.logicx`:** `Region::flex` y `Track::flex` en `logic_project_file`; los campos, en `logicx-campos.md`.
- **Plug-ins de terceros en `.logicx`:** se escriben con la ficha de Logic 13 (`audio_unit`, en `logic_project_write.cc`). COFFEE cambia además el identificador de su estado al pasar de un sistema a otro.

## Versión, instalador y actualizaciones (29-12-2026)
**Publicada la 0.6.0 alpha** ese día, con `OpenLogic-Setup.exe`, su `.sig` y el `.zip`.
- **Versión propia** en `gtk2_ardour/logic_version.h`; la de Ardour (9.11) no se toca, porque de ella dependen la carpeta de ajustes y los proyectos. Sale en la pantalla de carga, en About, en Settings y en las propiedades del `.exe` (`openlogic_version.rc`).
- **Logo nuevo:** lo dibuja `herramientas/logo.py`, que lo pone en el programa, el icono, el instalador, el README y la web. Por debajo de 48 px lleva menos líneas.
- **Actualizaciones** (`logic_update.cc`): lee las versiones de GitHub, como mucho una vez al día, y descarga el instalador en `%LOCALAPPDATA%\OpenLogic9\updates`. Solo avisa con el programa quieto. Red y firma, con WinHTTP y BCrypt de Windows.
- **Firma:** ECDSA P-256 sobre `OpenLogic <versión> <SHA-256>`. La clave está en `.local/firma`, fuera de git; la pública, en `logic_update_key.h`. **Si se pierde la clave, los OpenLogic instalados no aceptan más actualizaciones.**
- **`install.ini`**, junto a `bin`, dice cómo llegó la copia: `setup` se actualiza sola, `zip` solo avisa. La que se compila aquí no lo tiene y no busca nunca por su cuenta. La casilla del instalador cuenta una vez; después manda Settings.
- **Proyectos con doble clic:** si OpenLogic ya está abierto, el segundo le pasa la ruta (`WM_COPYDATA`) y se cierra. Los argumentos se leen en UTF-8, para los nombres con acentos.
- **Hacer una versión:** cambiar `logic_version.h`, `compilar.ps1 -Publico`, `python herramientas/empaquetar.py` y subir a la release `v<versión>-alpha` `OpenLogic-Setup.exe`, `OpenLogic-Setup.exe.sig` y el `.zip`. Sin el `.sig` nadie recibe la actualización.
- **Probar sin GitHub:** `OPENLOGIC_UPDATE_URL` con un servidor en `http://127.0.0.1`. La firma se exige igual.

## Diferencias con Logic
- Choose a Project: sin la sección `Sound Library` (la ventana sí existe, aparte); `Live Loops Grids` y `Demo Projects` salen vacíos. `Details` no tiene `Spatial Audio` ni `Surround`.
- Create New Track: `Load Default Patch` pone el patch propio *Natural Vocal*. Sin `Use External Instrument plug-in`.
- Channel EQ no tiene Q-Couple, Processing ni HQ.
- Bounce ofrece FLAC en lugar de AAC.
- Assets: aquí el audio siempre se copia al proyecto y se convierte a su frecuencia; en Logic las dos cosas vienen apagadas.
- El botón `Track` de la automatización no cambia a automatización de región.
- Los elementos sin función están apagados (Page Setup, Print) o no aparecen (Dolby Atmos).
- Las esquinas de los diálogos las redondea Windows 11, a 8 px y no a 15.
- Las ventanas propias de los VST se ven como las hizo cada fabricante; solo el marco es de OpenLogic.
- Fuera de alcance: sonidos, loops, dibujos e iconos de Apple, el motor real de los Session Players, la separación de pistas, y los teclados y pads en pantalla del iPad.
- El LCD no se tiñe de rojo al grabar: Logic 13 lo deja normal. Con Solo sí pasa a amarillo pálido.
- Cuantizar guarda la posición tocada de cada nota: cambiar de valor siempre parte de ella.
