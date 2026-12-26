# Cambios hechos sobre Ardour 9.11

Código en `ardour/`, rama `openlogic`. Se compila con `compilar.ps1`.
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
- Barra de menús y menús de pista y región como en Logic (`logic_menu.cc`). Los menús originales de Ardour están en los submenús `More` y `Region`.
- Diálogos New Tracks, Bounce y Track Stack propios (`logic_dialogs.cc`).
- Sync, Shuttle, Panic, ir al final y reproducir rango salen de la barra; las acciones siguen existiendo.

## Mecánicas
| Tecla | Acción |
|---|---|
| `Alt+M` | Mostrar u ocultar la barra de menús |
| `X` | Mixer en el panel inferior |
| `E` | Editores en el panel inferior |
| `I` / `D` | Inspector / List Editors |
| `F` / `O` / `Alt+P` | Browser / Project Files / Note Pad |
| `Alt+B` | Rejilla de Live Loops |
| `Ctrl+Shift+D` / `Ctrl+Shift+U` | Crear / deshacer Track Stack |
| `Ctrl+F` / `Alt+Q` | Carpeta de tomas / Quick Swipe Comping |
| `L` | Loop de la región |
| `V` | Ocultar o mostrar todas las ventanas de plugins |
| `T` y letra | Menú de herramientas: T puntero, P lápiz, I tijeras, R marquee, X flex, U automatización |
| `C` | Ciclo; si no hay ninguno, crea compases 1 a 5 |
| `U` | Ciclo según la selección, redondeado a compases |
| `Z` | Zoom a la selección y vuelta atrás |
| `G` / `B` | Pistas globales / Smart Controls |
| `M` / `S` | Mute de regiones / solo de pista |
| `R` / `K` / `Shift+K` | Grabar / metrónomo / grabar con cuenta previa |
| `Ctrl+T` / `Ctrl+J` / `Ctrl+R` | Dividir / unir / repetir |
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
- Loop en el inspector: repite la región hasta la siguiente, u ocho compases; al quitarlo borra esas copias.

## Cómo funciona cada función nueva
- **Summing Stack:** un bus por el que pasan las subpistas. **Folder Stack:** un bus sin señal cuyos Mute, Solo y Volume mueven un VCA oculto.
- **Tomas:** cada toma es una playlist de la pista y el comp es la playlist activa. Al parar una grabación que pisa material, las pasadas se separan solas en tomas.
- **Automatización:** la curva se dibuja encima de las regiones y la cabecera muestra modo, parámetro y valor. Se elige otro parámetro en su menú. Las pistas bajas crecen a 64 px mientras se ve y vuelven a su altura. Los carriles separados de Ardour siguen en `More`.
- **Channel EQ:** un clic en el hueco EQ inserta el EQ de Ardour y lo abre.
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
- **Proyecto nuevo:** `Snap` empieza encendido y `Empty Project` abre Create New Track. El audio arranca solo con los últimos dispositivos; Audio/MIDI Setup solo sale si fallan o la primera vez.
- **Cambios sin guardar:** aviso al estilo de macOS (`ask_buttons` en `logic_dialogs.cc`). `Don’t Save` en un proyecto sin nombre lo manda a la Papelera de Windows, no lo borra.
- **Diálogos de nombre** (`libs/widgets/prompter.cc`): sin barra de título de Windows.

## Escrito el 25-12-2026, sin compilar ni probar
- **LCD:** empieza en la vista reducida de Logic; la completa es `Custom`, en su flecha. La elección no se guarda entre sesiones.
- **Barra superior:** luces, título del proyecto y menús solo con `Alt+M`. Con cambios sin guardar, punto en la luz roja.
- **Low Latency** sale de la barra; sigue en los menús.
- **Menús y avisos:** ver `animaciones.md`.
- **Pantalla de carga** (`splash.cc`): ver `pantalla-de-carga.md`.
- **Fluidez:** iconos y textos se preparan una vez y se reutilizan (`logic_widgets.cc`); Live Loops y el EQ solo se repintan si algo cambia; el medidor de cada pista repinta su trozo; cabezal, LCD, metrónomo y desplazamiento van una vez por fotograma de la pantalla (`Timers::smooth_connect`). El lienzo recorre sus objetos una vez por dibujo, no dos. Falta medir cuánto tarda cada dibujo: a 144 Hz hay 6,9 ms.
- **Panorama** (`logic_pan.cc`): la misma perilla en el Mixer y las cabeceras. Clic derecho, `Stereo Pan` o `Balance`; un extremo cambia el ancho; `Ctrl` clic invierte y el arco sale naranja.
- **Ancla:** fila `Anchor` bajo la onda, en el editor de audio. Es la *sync position* de Ardour, y es lo que se ajusta a la rejilla. Doble clic la quita.
- **Archivos nuevos:** `logic_bounce`, `logic_capture`, `logic_chooser`, `logic_pan`, `logic_project_settings`, `logic_sampler`, `logic_silence` y `editor_logic_edit`. Ningún archivo propio pasa de 1000 líneas.

## Limpieza de Ardour (26-12-2026, sin compilar ni probar)
- **Fuera:** 1248 archivos, unas 405 000 líneas. Motores de audio de Linux y Mac, ventanas X11 y Quartz, programas de consola (`headless`, `luasession`, `session_utils`), pruebas, `doc`, `tools` salvo `autowaf.py` y `fmt-bindings`, proyectos de MSVC, temas e iconos de Ardour, guiones de Lua que no se instalaban, y código que nada usaba.
- **Solo Windows:** en 407 archivos se quitaron las ramas de Mac, Linux y MSVC y los bloques `#if 0`. El preprocesador da el mismo resultado antes y después. Esta copia ya no compila en otros sistemas.
- **Se queda:** superficies de control MIDI, traducciones, el motor `dummy` y las bibliotecas de terceros que se compilan.
- **Recuperar un archivo:** `git checkout HEAD -- <ruta>`.
- **Más ligeros:** List Editors, los Track Stacks cerrados y las tomas ya no rehacen su contenido en cada dibujo o consulta.

## Envíos, buses y comandos de Logic 11 (26-12-2026, sin compilar ni probar)
Escrito en un Mac sin compilador a partir de `logic-pro-reference/`, el recorrido por Logic Pro 11. Hay que compilarlo antes de darlo por bueno.
- **Buses** (`logic_sends.cc`): numerados del 1 al 256. Un bus es una pista auxiliar de Ardour con su número guardado en la interfaz (`logic <id>`, propiedad `bus`); los que no tienen reciben el menor libre. El menú enseña del 1 al 32 y el resto en grupos de 32; los usados dicen `Bus 3 → Reverb`. Elegir uno libre crea su `Aux N`. Se apagan los que harían un circuito.
- **Envíos:** `Post Pan`, `Post Fader`, `Pre Fader` e `Independent Pan`. Anillo verde tras el panorama, azul antes de él, amarillo con panorama propio; en `Pre Fader` la perilla va a la izquierda. Al pasar el puntero, el nombre cambia por encendido y menú. Cambiar de bus conserva nivel y modo.
- **De dónde sale el modo:** no se guarda aparte, se lee del motor. `Post Pan` = panorama enlazado; `Post Fader` = panorama en *bypass*; `Pre Fader` = además, antes del fader; `Independent Pan` = panorama sin enlazar.
- **Copiar:** `Copy Fader to Send` y `Copy Pan to Send`.
- **Salida:** `Stereo Out`, `No Output`, `Bus` y `Other Outputs…` (la matriz de Ardour), para todos los canales seleccionados. Una subpista de una pila de suma sale de ella al cambiar de salida.
- **Sends on Faders:** botón y menú en la barra del Mixer. Faders dorados con el nivel del envío elegido; las pistas sin ese envío se quedan sin fader; el panorama solo aparece si el envío tiene el suyo. Los auxiliares y Stereo Out no cambian, el inspector tampoco.
- **Mixer:** `Edit` selecciona por tipo, color o silencio e invierte; `Options` crea un auxiliar, una pila y abre `I/O Labels…`.
- **Motor** (`internal_send.cc`): sin panorama, un envío mono solo llegaba al canal izquierdo del bus; ahora llega a todos.
- **Edit:** `Select` añade `All Following`, `All Following of Same Track`, `All Inside Locators`, `Empty Regions` y `Overlapped Regions`; `Move`, `Nudge Left/Right`; y el menú `Trim`. **Navigate:** `Go To` con localizadores y marcadores.
- **Tomas:** `Export Take to New Track` y `Move Take to New Track`.
- **MIDI Transform** (`logic_transform.cc`; menú `Functions` y clic derecho en una región): 17 de los 18 preajustes de Logic, sobre las notas de las regiones elegidas. Los que llevan `…` piden un número. Las regiones que son copia de otra comparten notas, así que cambian una sola vez. Las cantidades al azar son nuestras: Logic no las documenta. Falta la ventana con condiciones y operaciones, y el preajuste de *pitch bend*.
- **Eventos MIDI:** `Delete MIDI Events` (duplicados, dentro o fuera de los localizadores) y `Separate MIDI Events` (por nota o por canal). Separar crea una pista de instrumento por nota, 32 como mucho, y silencia la región original.
- **Pistas:** `Select Tracks` (todas, silenciadas, en solo, mismo color, audio, instrumento, auxiliares) y `Name Tracks by Region Name`.
- **Navigate:** mover los localizadores la longitud del ciclo, ir al inicio o al final de la selección, marcadores de las regiones elegidas y borrar el marcador del cabezal.
- **Mix:** `Create Track Automation` pone 1 o 2 puntos de volumen y panorama en los bordes de las regiones, sin cambiar la curva.
- **Atajos:** los comandos nuevos son acciones de `Editor`, sin tecla asignada.
- **No está:** crear VCA desde el Mixer, que no dibuja canales VCA.

## Efectos de Logic (26-12-2026, sin compilar)
Los 103 efectos de `ardour/libs/plugins/logic.lv2`, un paquete LV2 propio. Los parámetros, rangos y valores iniciales salen de `logic-pro-reference/05-plugins-efectos.md`; los algoritmos son nuestros, con técnicas conocidas. **No suenan igual que los de Logic:** hacen lo mismo, con otro carácter.
- **Qué se comprobó:** las fórmulas, pasadas a JavaScript y medidas con señales de prueba (umbrales, curvas, tiempos, latencia, afinación, sonoridad) y con valores al azar. **Qué no:** que compile, que Ardour lo cargue, el gasto de procesador ni cómo suena con música.
- **Archivos:** `effect.h` (piezas comunes: filtros, retardos, seguidores, sobremuestreo), `voice.h` (altura de una voz y PSOLA), `fft.h`, `tank.h` (reverb de ocho retardos), `parts.h` (lo que comparten varias familias), un `.cc` por familia y `plugin.cc` (el enlace con LV2). Los pedales están en `pedals_tone.h` y `pedals_time.h`; el Pedalboard, en `pedals.cc`.
- **Añadir o cambiar un control:** va en `ports.h` (o `pedal_ports.h`, `multi_ports.h`) y en el `.ttl.in` de su familia, en el mismo orden y en las dos versiones, estéreo y `#mono`. Si no coinciden, cada mando mueve otro parámetro.
- **Mono:** cada efecto está dos veces, porque uno de dos entradas en una pista mono solo suena a la izquierda. El menú elige la versión.
- **Menú Audio FX:** por familias, como en Logic. `Other Plug-ins…` abre el de Ardour, con los VST. Channel EQ sigue siendo `a-eq`.
- **Ventana** (`logic_effects.cc`): los mandos en grupos y, encima, lo que el efecto mide. El Compressor tiene pestañas con sus siete circuitos y aguja de reducción; el Tuner, nota y aguja. Los plug-ins ajenos sin ventana propia enseñan ahora también sus medidores.
- **Cadena lateral:** se enciende con `Side Chain` y se conecta en `Side Chain and Connections…`.
- **Compás:** los que tienen patrón (Step FX, Phat FX, Beat Breaker, Remix FX, Total Tremolo, Trem-O-Tone, Pedalboard) reciben de Ardour la posición y van alineados con el compás; parado, siguen contando a su aire. Un cambio de compás a mitad de canción puede desplazar los patrones largos.
- **Match EQ:** 1) `Current Learn` mientras suena la pista; 2) `Reference Learn` mientras suena la referencia, en la misma entrada o en la cadena lateral (`Reference Source`); 3) `Match`. Lo aprendido se guarda con la sesión.
- **Pedalboard:** ocho huecos en dos buses. Cada hueco enseña tres mandos del pedal elegido; en el centro, el pedal está como en Logic. Si se mueve el de Rate o Time, deja de seguir el tempo.
- **Latencia:** Linear Phase EQ y Match EQ 6144 muestras (Match EQ con fase mínima, 4096), Spectral Gate 2048, EnVerb y Space Designer 1024, Vocal Transformer y Pitch Correction 50 ms. Ardour la compensa.

| Efecto | Qué le falta frente a Logic |
|---|---|
| Space Designer | solo sus reverbs sintetizadas; no lee respuestas grabadas |
| Delay Designer | 8 repeticiones, no 26, y sin su pantalla |
| Amp Designer, Bass Amp Designer | modelos aproximados, no medidos en amplificadores; un solo micrófono |
| EVOC 20 Filterbank | curvas fijas en vez de un fader por banda |
| ChromaVerb, Phaser, AutoFilter y los demás con pantalla | mandos sin gráfico |
| Pitch Correction | sin elegir notas sueltas en el teclado |
| Pedales sueltos | circuitos parecidos, no copiados; los rangos de sus mandos son estimados. Phaze 2 empieza a 1/1 porque el menú no tiene 1.5 compases |
| Pedalboard | un solo pedal de cada tipo a la vez, tres mandos por pedal, y sin arrastrar: el orden es el de los huecos |
| Match EQ | sin analizador ni curva a la vista; no lee archivos arrastrados; sin fase de latencia cero. Recalcula la curva dentro del audio: con un búfer pequeño, mover un mando puede dar un corte |
| MultiMeter | diez bandas en vez de 63; sin goniómetro |
| Phat FX | orden de la cadena fijo; sin los últimos tipos de filtro del menú |
| Step FX | sin longitud ni silencios por paso, ni curvas en la envolvente |
| Beat Breaker | sin gráfica ni curvas; los patrones son nuestros, con los nombres de Logic |
| Remix FX | mandos en vez de pads; algunos valores iniciales cambian para que se oiga algo al encender |

**No están:** Binaural Post-Processing (no se pudieron leer sus opciones), I/O (Ardour ya tiene `Insert`) ni Auto Sampler (es un muestreador, no un efecto).

## Efectos MIDI (26-12-2026, sin compilar)
Los nueve del menú `MIDI FX` de Logic. Ocho son plug-ins LV2 (`ardour/libs/plugins/logic_midi.lv2`); el Scripter es un guion Lua (`ardour/share/scripts/logic_scripter.lua`). Los parámetros salen de `logic-pro-reference/06-efectos-midi.md`; el código es nuestro.
- **Qué se comprobó:** los ocho LV2, pasados a JavaScript: ritmo exacto a una o dos muestras, sin deriva en 30 s, ninguna nota colgada con notas y mandos al azar. Además, otra lectura completa del código, sin fallos de compilación a la vista. **Qué no:** que compile, que Ardour lo cargue, las ventanas, ni el Scripter, que no se ha ejecutado nunca.
- **Fila MIDI FX:** encima de Input, en verde, en las pistas de instrumento y MIDI. Clic en el hueco para el menú; en el efecto, para su ventana; Alt-clic lo apaga; clic derecho, mover o quitar. Siempre van delante del instrumento. Sin pistas de instrumento, la fila no aparece.
- **Archivos:** `midi.h` (base: notas que suenan, notas programadas, escalas, valores de nota), `arpeggiator.cc`, `chords.cc`, `events.cc` (Modifier, Note Repeater, Randomizer, Transposer, Velocity Processor), `modulator.cc` y `plugin.cc` (LV2).
- **Añadir o cambiar un control:** en `ports.h` y en `midi.ttl.in`, en el mismo orden, y en las filas de `rows_of ()` (`logic_effects.cc`).
- **Notas colgadas:** cada tecla recuerda qué nota hizo sonar, así que mover un mando con ella pulsada no la deja sonando. Al apagar el efecto, él mismo termina sus notas.
- **Posición de la canción:** Ardour la envía casi en cada ciclo y redondeada, así que los efectos llevan su propia cuenta y solo saltan si la diferencia pasa de 0,01 negras. Vale también para los de audio (`logic.lv2/plugin.cc`).
- **Arpeggiator:** con `Input Snap: Link to Rate` y la canción en marcha, los pasos caen en la rejilla de la canción; una nota hasta 15 ms tarde aún entra en su paso. Parado, empieza con la primera nota.
- **Chord Trigger:** 1) `Learn`; 2) la tecla que disparará; 3) las notas del acorde (repetir una la quita); 4) apagar `Learn`. Los acordes se guardan con la sesión.
- **Scripter:** para escribir uno propio, copiar el archivo a la carpeta `scripts` de la configuración con otro nombre dentro (`name`). Sale en `Other Plug-ins…`.

| Efecto | Diferencia con Logic |
|---|---|
| Arpeggiator | Las variaciones 2 a 4 y las cinco teclas del Remote Range (Latch, Delete Last, Clear, Silent Capture, Play) son definiciones nuestras. Sin patrones guardados, Grid Capture, arrastrar MIDI ni Lock As Played Order |
| Scripter | Lua, no JavaScript: los guiones de Logic no sirven tal cual. Sin editor propio. No deja pasar mensajes de 64 bytes o más (SysEx largos), por un límite de Ardour |
| Modulator | `To` sin Learn MIDI ni parámetros de otros plug-ins; sin osciloscopios, solo dos medidores |
| Modifier, Randomizer | Sin el evento Tuning |
| Velocity Processor | Los límites iniciales de Range (1–127) son estimados |
| Chord Trigger | Doce notas por acorde como mucho |
| Todos | Mandos en vez de sus gráficos; los que cambian las notas enseñan un teclado con las que suenan. Sin `Record MIDI to Track Here` |

## Diferencias con Logic
- Choose a Project: sin `Sound Library` (no hay biblioteca); `Live Loops Grids` y `Demo Projects` salen vacíos. `Details` no tiene `Spatial Audio` ni `Surround`.
- Create New Track: sin `Load Default Patch`, por lo mismo.
- Channel EQ usa a-EQ, el EQ de Ardour: 8 bandas, como en Logic, con otras curvas.
- Bounce ofrece FLAC en lugar de AAC.
- El botón `Track` de la automatización no cambia a automatización de región.
- Los menús `More` no existen en Logic. Los elementos sin función están apagados (Page Setup, Print) o no aparecen (Undo History, Dolby Atmos).
- Las esquinas de los diálogos las redondea Windows 11, a 8 px y no a 15.
- Las ventanas propias de los VST se ven como las hizo cada fabricante; solo el marco es de OpenLogic.
- Los diálogos menos usados de Ardour conservan su distribución, con los colores del tema.
- Fuera de alcance: samples, loops, sonidos, Flex Pitch, el motor real de los Session Players y separación de pistas.
