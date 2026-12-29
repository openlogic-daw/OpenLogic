# Proyectos de Logic Pro (`.logicx`)

Estado a 29-12-2026: **importar y exportar están compilados y probados dentro de OpenLogic, y lo exportado abre en Logic 13.**

Probado con `test.logicx`, una copia suya modificada (región MIDI fuera de la cuadrícula, una silenciada y una repetida), *01 Hip Hop* (34 pistas, 253 notas, 70 BPM) y *Neon Dreams*: nombres, faders y posiciones exactos, también en una sesión con pistas y tras guardar y reabrir. Un solo Undo quita las regiones y el tempo; las pistas se quedan.

Sin probar en el programa: marcadores, fundidos, cambios de tempo a mitad, arrastrar la carpeta, la ruta por el menú y escucharlo. Los clips de Live Loops no se importan; el aviso final lo dice.

**Mixer y automatización (29-12-2026):**
- Faders, pan, Mute, Solo, grupos, salidas, buses con su Aux, envíos (nivel, Pre/Post, apagados), Track Stacks y Stereo Out. Si un número de bus está ocupado, se usa el primero libre.
- Lo que no está instalado queda en su ranura, en gris oscuro y con su nombre (`UnknownProcessor` con tipo `logic`): el sonido pasa sin cambios y se conserva al guardar. Un instrumento que falta deja la pista muda. Los de terceros que sí están se ponen en su sitio con sus valores de fábrica; el aviso lo dice.
- Automatización de volumen, pan, Mute y envíos, de pista y de región. Entre dos puntos, la curva del motor no es la de Logic: se añaden puntos solo donde se separaría más de 0,4 dB.
- Se guarda una copia del `ProjectData` original en la carpeta `logic` del proyecto.
- Un envío o una salida a un bus sin Aux no se conecta: en Logic tampoco sonaría.
- Un `/` en el nombre de una pista pasa a `_`: el motor no lo admite.

## Qué es un `.logicx`
Una carpeta que el Mac enseña como un archivo. Lo importante:
- `Alternatives/000/ProjectData`: la canción, en un binario que Apple no documenta.
- `Alternatives/000/MetaData.plist`: tempo, tonalidad y frecuencia.
- `Resources/ProjectInformation.plist`: qué alternativa está activa.
- `Media/Audio Files/`: el audio.

El formato se conoce por [LogicProFormatWriter](https://github.com/jonkubis/LogicProFormatWriter) (licencia MIT, `PROJECTDATA_FORMAT.md`) y por los 13 proyectos de Apple de `Documents\Logic-Pro-Library-bundle`. Descubierto aquí: el número que sigue al nombre de un canal, menos 1, es su tira del mezclador (253 de 253, y vale para las versiones que no guardan identificador). Desde Logic 11.1 el identificador de la tira ya no está al final del registro.

## Importar
`logic_project_file` lee y no depende de Ardour; `logic_project_import` crea las pistas. Se llega desde File ▸ Import ▸ Logic Projects… (se elige la carpeta), soltando la carpeta en la línea de tiempo, o con `import_project` y `kind: "logic"`. Una carpeta de OpenLogic abre la ventana de antes (Import Mixer Strips).

- **Entra:** pistas de audio e instrumento con nombre, volumen y pan; regiones de audio (recorte, ganancia, fundidos, mute, bucle); regiones MIDI (notas, controladores, transposición, velocidad); lo que suena de las carpetas de tomas; tempo, compás, tonalidad y marcadores.
- **No entra, y se avisa al terminar:** ajustes de plug-ins que no son de JUCE, automatización de plug-ins, crossfades, tomas que no suenan, alternativas de pista y notas silenciadas.
- **No entra, y no se avisa:** celdas de Live Loops, colores de región, Flex, la curva de los fundidos (salen rectos), Dynamics de las regiones MIDI y a qué bus va cada canal.
- Un instrumento VST con el mismo nombre que el del Mac se pone solo, con su sonido de fábrica.
- Si el proyecto abierto ya tiene pistas, conserva su tempo.

`test.logicx`, del usuario y guardado con Logic 13.0 (7801), sale igual que en la captura que lleva dentro: es la primera prueba propia con audio y MIDI en la línea de tiempo.

Comprobado solo el lector: los 13 proyectos de Apple, unos 45 de muestra públicos, y 300 copias dañadas a propósito sin ningún cuelgue. Ninguno de los de Apple tiene audio en la línea de tiempo: son Live Loops.

## Exportar (29-12-2026)
`logic_project_export` recorre la sesión y `logic_project_write` escribe el `ProjectData`, sin depender de Ardour. La base es `logic_project_seed.h`: un proyecto vacío hecho por nosotros en Logic 13, con una pieza de cada clase, 14 KB comprimido y sin datos personales.

- **Va:** pistas, stacks, Aux, buses, envíos, salidas, faders, pan, Mute, Solo, grupos y colores; audio (recorte, ganancia, fundidos rectos, bucles, Mute), notas y controladores; automatización de volumen, pan, Mute y envíos; tempo, compás, tonalidad y marcadores; plug-ins de Logic en gris, tal como vinieron, y los VST3 de JUCE con sus ajustes.
- El audio se escribe en WAV de 24 bits con los dos lados juntos. Si pasa de 0 dB se baja y la región lo devuelve.
- **No va:** instrumentos y efectos propios de OpenLogic (ACE), VST2, VST3 que no sean de JUCE, automatización de plug-ins, Flex por separado, tomas y crossfades. Lo que es de plug-ins se avisa al terminar.
- Los puntos que OpenLogic añade para imitar una curva de Logic vuelven como puntos visibles.
- A 88,2 kHz o más, Logic lo abre a 48 kHz; se avisa.
- Si hay un grupo, Logic abre su ventana *Grupos* al cargar.

**Comprobado:** doce proyectos leídos, reescritos y releídos; siete (cuatro de Live Loops, *01 Hip Hop*, `mix` y *Paper Moons*) con el viaje entero por OpenLogic. Las diferencias son el color de canales que no traían ninguno, los marcadores sin nombre, y el fader de lo automatizado, que toma el valor de la curva.

Una región en la pista principal de un stack pasa a sus subpistas de instrumento, porque aquí esa pista no tiene regiones.

## Guardar: propuesta de antes
Guardar *solo* en el formato de Logic perdería datos: Logic no entiende los VST de Windows, y del formato se conoce en torno al 65 %. La propuesta es un `.logicx` con las dos cosas:
1. `ProjectData` y el audio, para que Logic lo abra.
2. El proyecto completo de OpenLogic en una carpeta aparte, para no perder nada al volver a abrirlo aquí. Si Logic lo ha modificado después, se lee lo de Logic.

Falta saber:
- si Logic conserva esa carpeta al guardar (se prueba en el macOS emulado);
- los datos de partida: Logic no abre un archivo hecho desde cero, hay que rellenar uno suyo. LogicProFormatWriter trae uno (unos 62 KB, MIT); los de Apple no se pueden repartir.
