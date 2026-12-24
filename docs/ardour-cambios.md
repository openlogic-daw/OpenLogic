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
- **Choose a Project** (`session_dialog.cc`): New Project, Recent y plantillas. `Details` muestra rejilla musical, tempo (con `Tap Tempo`), tonalidad, compás y fotogramas; con el audio en marcha, también los dispositivos. `Name` y `Location` son propios: Ardour guarda en disco desde el principio y Logic los pide al guardar.
- **Proyecto nuevo:** `Snap` empieza encendido y `Empty Project` abre Create New Track. El audio arranca solo con los últimos dispositivos; Audio/MIDI Setup solo sale si fallan o la primera vez.
- **Cambios sin guardar:** aviso al estilo de macOS (`ask_buttons` en `logic_dialogs.cc`). `Don’t Save` en un proyecto sin nombre lo manda a la Papelera de Windows, no lo borra.
- **Diálogos de nombre** (`libs/widgets/prompter.cc`): sin barra de título de Windows.

## Diferencias con Logic
- Choose a Project: sin `Sound Library` (no hay biblioteca); `Live Loops Grids` y `Demo Projects` salen vacíos. `Details` no tiene `Spatial Audio` ni `Surround`.
- Create New Track: sin `Load Default Patch`, por lo mismo.
- Channel EQ tiene 6 bandas (las de a-EQ, el EQ de Ardour), no 8, y no muestra el espectro.
- Bounce ofrece FLAC en lugar de AAC.
- El botón `Track` de la automatización no cambia a automatización de región.
- Los menús `More` no existen en Logic. Los elementos sin función están apagados (Page Setup, Print) o no aparecen (Undo History, Dolby Atmos).
- Las esquinas de los diálogos las redondea Windows 11, a 8 px y no a 15.
- Las ventanas propias de los VST se ven como las hizo cada fabricante; solo el marco es de OpenLogic.
- Los diálogos menos usados de Ardour conservan su distribución, con los colores del tema.
- Fuera de alcance: samples, loops, sonidos, afinación, el motor real de los Session Players y separación de pistas.
