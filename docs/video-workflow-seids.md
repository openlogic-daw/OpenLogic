# Workflow de Logic Pro: video de SEIDS

Fuente **D**: youtube.com/watch?v=PkMp2mWlb5U (SEIDS, 1-12-2026, 15:28), más tres capturas del usuario. Analizado el 25-12-2026.
**Estado:** el apartado 1 (LCD, menús, título y orden de botones) y las animaciones de menús y avisos están escritos en el código, **sin compilar ni probar**. Los trucos del apartado 2 siguen sin programar.

Objetivo del usuario: que OpenLogic haga todo lo que se enseña en el video.

Cómo leerlo:
- **Visto:** sale en el video. Los tiempos van en minutos y segundos.
- **Código:** leído en `ardour/` sin abrir el programa; falta probarlo.
- **Propuesta:** idea mía, pendiente de decidir.
- Capturas: `referencias/logic13/video/d-SSSS-*.jpg`, donde `SSSS` son segundos.
- Medidas en píxeles del video a 1920 de ancho. Las cápsulas miden 27 de alto y en OpenLogic 36: **multiplicar por 1,3** (aproximado).

---

## 1. Cambios pedidos en la barra superior

### 1.1 LCD reducido por defecto (`d-0108`, `d-0095`)

Visto: solo cuatro datos y la flecha. No hay SMPTE, localizadores, `/16`, `No In`, `No Out`, CPU ni HD.

```
┌───────────────────────────────────────┐
│ 021  2   │   110    │   4/4  •  │  ⌄  │
│          │   KEEP   │   Cmaj    │     │
│ BAR BEAT │   TEMPO  │           │     │
└───────────────────────────────────────┘
```

| Pieza | Desde el borde izquierdo | Detalle |
|---|---|---|
| Caja | 0 a 202, alto 37 | fondo `#101010` sobre barra `#1c1c1c`, radio de unos 7 |
| Compás | 13 a 52 | cifra grande y fina; tres dígitos, con los ceros sobrantes casi invisibles |
| Tiempo | 65 a 76 | misma cifra grande |
| `BAR`, `BEAT` | centros 33 y 70 | abajo, pequeño, azul grisáceo |
| Separadores | 91, 140, 189 | verticales, casi invisibles |
| Tempo | centro 116 | `110` sin decimales, `KEEP` en negrita pequeña, `TEMPO` abajo |
| Compás y tono | centro 164 | `4/4` arriba, `Cmaj` abajo |
| Punto | 183, arriba | indicador pequeño; parece la actividad MIDI, sin confirmar |
| Flecha | centro 195 | menú de vistas |

- Equivale a unos **262 × 48** en OpenLogic. El actual mide 597 × 46.
- Texto en blanco azulado. Con un Solo activo, todo pasa a **amarillo pálido**: cifras, etiquetas, punto, `KEEP` y tonalidad. En OpenLogic hoy no cambia (era el punto 3.5 del plan, descartado; esta captura lo confirma en Mac).
- No hay línea de progreso debajo, ni parado ni reproduciendo.

Código: `Lcd::_mode = Lcd::Custom` en `logic_bar.cc` es la vista completa y es la inicial. Ninguno de los siete modos actuales es este: `Beats & Project` ocupa el mismo ancho y muestra cuatro cifras de posición. Hace falta una vista nueva y que el ancho cambie con ella. La completa debe seguir en la flecha.

Guía de Apple (10.1 a 10.4): la vista que muestra compás, tiempo y propiedades del proyecto (tempo, tonalidad y compás) se llama **Beats & Project**; la completa, con localizadores, MIDI y CPU, es **Custom**. En OpenLogic se usan esos dos nombres. Fuente: help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcp5bdd6d9d.html

### 1.2 Menús ocultos

Visto: la ventana no muestra File, Edit, Track, Navigate, Record, Mix, View, Window ni Help.

Matiz: Logic sí los tiene, en la barra de menús de macOS, que en este equipo se oculta sola. En 4:00 la autora abre **Record** ahí arriba. Por eso no deben desaparecer, solo esconderse.

| Requisito | Detalle |
|---|---|
| Por defecto | ocultos, también en un proyecto nuevo y al reabrir |
| Combinación | los muestra; pulsarla otra vez, `Esc` o elegir una opción los oculta |
| Tecla | **`Alt+M`**, decidida por el usuario: estaba libre en `ardour.keys.in`. `F10`, lo habitual en Windows, ya abre una vista guardada |
| Atajos | todos deben funcionar con los menús ocultos |
| Tamaño | mostrarlos no debe mover el resto de la ventana |

Código: se añaden en `ARDOUR_UI::build_menu_bar` (`ardour_ui_ed.cc:934`).

### 1.3 Título del proyecto junto a los botones (`d-0108`, tercera franja)

Visto, de izquierda a derecha: tres luces, icono de documento, `End of time  - Tracks`. No aparece el nombre del programa ni su logo.

| Pieza | Medida |
|---|---|
| Luces | centros en x 12, 30 y 47; y 16; diámetro 11 |
| Icono de documento | x 69 |
| Texto | desde x 78, gris medio, grueso intermedio |

- **Cambios sin guardar:** un punto oscuro dentro de la luz roja. OpenLogic pone hoy un `*` en el nombre.
- **Ventana sin foco:** las tres luces en gris oscuro y el título más apagado (segunda captura del usuario).

Código: `Caption::paint` (`logic_window.cc`) dibuja logo y `OpenLogic` junto a las luces, y el título a la derecha del todo. El texto sale de `ARDOUR_UI::update_title` (`ardour_ui2.cc:381`). El ancho fijo de `Caption::Caption` tendrá que depender del título, con recorte si es largo.

### 1.4 Resto de la barra

| Zona | En el video | En OpenLogic |
|---|---|---|
| Paneles | Browser, Inspector, Quick Help, Toolbar | igual; al Browser le falta el **punto rojo** de avisos |
| Editores | **lápiz**, Smart Controls, Mixer | Smart Controls, Mixer, lápiz: cambiar el orden |
| Transporte | retroceder, avanzar, inicio, play, grabar, ciclo | igual |
| Modos | Replace, afinador (apagado), Solo | sobra Low Latency por defecto |
| Cuenta | `1234` encendido: círculo violeta. Metrónomo: icono violeta sin relleno | comprobar que el metrónomo no se rellene al estar así |
| Volumen | ranura negra sin color, 89 de ancho | igual |
| Barra de pistas | tres menús de herramienta: puntero, Marquee y **tijeras** | solo dos |
| Cabecera | `+`, duplicar, `H` naranja y `S` dorada si están activas | revisar `S` |

---

## 2. Trucos del video

**25-12-2026:** todos están escritos; ninguno se ha compilado ni probado.

Estado: **Hecho** · **Parcial** (el motor existe, falta la forma de Logic) · **Falta**.

| # | Minuto | Truco | Teclas en Mac | Estado |
|---|---|---|---|---|
| 1 | 0:41 | Que suene una nota MIDI si empiezas en su mitad (Chase) | `⌥P` | Por probar. Chase solo tiene Notes |
| 2 | 1:39 | Repetir la sección del ciclo | `⌃⌘R` | Por probar |
| 3 | 2:02 | Cortar la sección del ciclo | `⌃⌘X` | Por probar |
| 4 | 2:24 | Insertar silencio del largo del ciclo | `⌃⌘I` | Por probar |
| 5 | 2:58 | Recuperar lo que tocaste sin grabar | `⇧R` | Por probar |
| 6 | 3:49 | Que lo recuperado en ciclo salga en tomas | menú Record | Por probar |
| 7 | 4:43 | Elegir las notas en la misma posición | `⇧P` | Por probar |
| 8 | 5:09 | Invertir la selección | `⇧I` | Por probar |
| 9 | 5:32 | Silenciar regiones | `⌃M` | Hecho con `M` |
| 10 | 6:06 | Elegir todas las silenciadas | `⇧M` | Por probar |
| 11 | 6:39 | Unir regiones, por pista | `J` | Por probar |
| 12 | 6:56 | Unir regiones de varias pistas en una | `⌘J` | Por probar |
| 13 | 7:16 | Quitar silencios | `⌃X` | Por probar |
| 14 | 8:07 | Ancla para alinear audio | – | Por probar |
| 15 | 9:41 | Audio a MIDI | – | Por probar |
| 16 | 10:41 | Marquee como segunda herramienta y reproducir la selección | `⌘` | Por probar |
| 17 | 11:14 | Crear puntos de automatización con Marquee | `A` y doble clic | Por probar |
| 18 | 11:41 | Loop repartido en pads | arrastrar | Parcial, por probar: sin la ventana de pads |
| 19 | 12:39 | Stereo Pan, ancho y canales invertidos | `⌃` clic, `⌘` clic | Por probar. Sin Binaural |

### 1. Chase (`d-0072`, `d-0076`)
- `⌥P` abre **Project Settings**, ventana flotante titulada `End of time - Project Settings`. Pestañas con icono: General, Audio, Recording, Smart Tempo, MIDI, Score, Movie, Synchronization, Metronome, Tuning, Assets.
- **MIDI** tiene General, Input Filter, **Chase** y Clip Length. En Chase: Notes (con Sustained e In No Transpose instrument channel strips), Program Change, Pitch Bend, Control Changes (0-15, 64-71, All Other), Aftertouch, Polyphonic Aftertouch, System Exclusive, Text Meta Events, Chase separate channels in All Channels instruments, Chase on cycle jump (con Notes) y Send full MIDI reset before chasing.
- Al quitar Notes se atenúan sus dos opciones hijas.
- General: Use musical grid; Only load plug-ins needed for project playback; Reset record enable state of Software Instrument tracks; Region automation takes priority over track automation; Use preset parameter value for regions without region automation.
- Código: Ardour ya persigue notas por pista y viene **activado** (`MidiTrack::_chase_notes`). Falta la ventana y un ajuste para todo el proyecto. Probar primero si ya suena.

### 2 a 4. Secciones del ciclo (`d-0121`)
Se marca el ciclo en la regla y se pulsa la combinación. No hay que elegir regiones: afecta a **todas las pistas y a los marcadores**. Los tres cambios ocurren en un fotograma y se deshacen de una vez.

| Acción | Resultado visto |
|---|---|
| Repetir | copia justo después del ciclo; lo siguiente se desplaza. Quedan elegidas solo las copias (47). El ciclo no se mueve |
| Cortar | desaparece y lo de la derecha retrocede. Queda elegido todo lo desplazado (247) |
| Insertar silencio | hueco en el ciclo; lo de la derecha avanza y queda elegido (247) |

Código: `Editor::cut_copy_section` cubre copiar, mover y borrar, pero parte de la selección de rango y del punto de edición, no del ciclo. `insert_time` existe, pero exige elegir pistas y abre un diálogo. **Riesgo:** Ardour avisa de que esas operaciones no tratan bien los cambios de tempo y compás.

### 5 y 6. Capture as Recording (`d-0205`, `d-0242-menu-record`)
- Con el transporte en marcha y sin grabar, se toca. Al parar, `⇧R` crea la región con lo tocado, elegida.
- Con ciclo y la opción **Create Take Folder**, cada vuelta queda como una toma: cabecera con flecha, número de la toma activa y nombre. Desplegada, una fila por toma; la activa en azul y las demás en gris. Un clic en una toma cambia el número (`4` a `3`).
- **Menú Record** visto (el principio queda cortado): Count-in ▸, Metronome Settings…, Use Musical Grid ✓, Allow Quick Punch-In ✓, Auto Input Monitoring ✓, Low Latency Monitoring Mode, Record Button Options ▸, Overlapping MIDI Recordings ▸, Overlapping Audio Recordings ▸, Recording Settings….

| Overlapping | Cycle Off | Cycle On | Replace |
|---|---|---|---|
| **MIDI** | Create Take Folder, Merge ✓, Overlap, Overlap/Merge Selected Regions, Create Track, Create Track Alternative | Create Take Folder, Merge ✓, Merge Current Recording Only, Create Tracks, Create Tracks and Mute, Create Track Alternatives | Region Erase, Region Punch, Content Erase ✓, Content Punch |
| **Audio** | Create Take Folder ✓, Create New Track, Create Track Alternative | Create Take Folder ✓, Create Tracks And Mute, Create Track Alternatives | no se ve |

- Código: no encontré nada parecido en Ardour. Hace falta guardar siempre el MIDI que entra por cada pista, con su posición y la vuelta del ciclo. Las carpetas de tomas ya existen (`logic_takes.cc`).

### 7 y 8. Notas en la misma posición
- Con una nota elegida, `⇧P` elige las que ocupan **la misma posición relativa** en los demás grupos. Luego `⇧I` y Suprimir dejan solo esas.
- El video no enseña el criterio exacto (compás, tiempo o división). Comprobarlo en la guía de Apple antes de programar.
- Código: Ardour tiene `Notes/invert-selection` en `Shift+I`, pero el Piano Roll de OpenLogic (`logic_editors.cc`) maneja sus propias teclas y no la incluye. `Shift+P` abre hoy las propiedades del editor.

### 9 y 10. Regiones silenciadas
- La región silenciada pasa a gris, con un punto antes del nombre. `⇧M` elige todas las del proyecto; después se borran o reactivan juntas.

### 11 y 12. Unir
- `J`: una región por pista. `⌘J`: una sola región en la primera de las pistas elegidas. En el video une cuatro pistas MIDI; no se ve con audio.
- Código: **`Ctrl+J` no es Join.** Llama a `editor-consolidate`, que consolida un rango. El botón de la barra de herramientas sí usa `combine-regions`. `J` sola recorta el inicio de la región.

### 13. Remove Silence (`d-0462-*`)
Ventana ancha sobre las pistas:
- Onda azul en fondo oscuro, escala de 100 a −100. Cada trozo que se conserva lleva un recuadro azul; lo que se quita queda casi negro. Se recalcula al cambiar un valor.
- Campos con flechas a los lados: **Threshold** (−31 dB en la prueba), **Minimum Time to accept as Silence** (parece 0.1000 sec), **Pre Attack-Time** (parece 0.0060 sec), **Post Release-Time** (0.0000 sec) y **Search Zero Crossing** ✓. El cursor tapa parte de dos cifras.
- A la derecha, el recuento: `14 Regions`. Abajo, `Cancel` y `OK` azul.
- El resultado son regiones sueltas que se pueden volver a estirar: el audio no se borra.
- Código: existe `StripSilenceDialog`, con umbral, duración mínima y fundido. Faltan el aspecto, los tiempos de entrada y salida, y el recuento.

### 14. Ancla (`d-0538`)
- Doble clic en el audio, pestaña **File**. Bajo la onda hay tres filas: `Anchor`, `Region` y `S. Loop`. Se arrastra el marcador de Anchor.
- Al mover la región, una línea vertical marca el ancla y otra el final. La etiqueta `Move Region:` da en `Position` **la posición del ancla**, no la del inicio.
- El ajuste a la rejilla se aplica al ancla. No funciona con Flex activado.
- La pestaña File trae su menú Audio File, Edit, Functions, View, el nombre del archivo, una vista general con recuadro y una regla en muestras. Era lo que faltaba en `visual-logic13.md`.
- Código: es la *sync position* de Ardour (`set-region-sync-position`). Falta el editor File para colocarla y mostrarla; comprobar si el arrastre actual la usa.

### 15. Audio a MIDI (`d-0597`, `d-0606`)
1. Buscar `flute` en el Browser, Loops & One-Shots, y arrastrar a la pista.
2. Doble clic, pestaña **Track**. El botón Flex pregunta: `Do you want to turn on Flex for track "…"? This is required to access Flex editing.` con `Cancel` y `Turn on Flex`.
3. Elegir **Flex Pitch**. El menú incluye también Flex Time: Rhythmic, Polyphonic, Speed (FX) y Tempophone (FX).
4. **Edit ▸ Create MIDI Track from Flex Pitch Data**. Aparece una pista de instrumento con las notas y se abre el Piano Roll.

- La autora avisa: va mejor con una sola melodía.
- Código: Flex Pitch ya está escrito ([flex.md](flex.md)), pero esto solo necesita detectar notas. Ardour incluye un analizador, `Polyphonic Transcription` (`libs/vamp-plugins`), que da nota y duración. **Propuesta:** opción directa `Create MIDI Track from Audio Region`, sin pasar por Flex. Calidad sin probar.

### 16 y 17. Marquee (`d-0666`, `d-0686`)
- Manteniendo `⌘` se dibuja un recuadro gris claro. `Espacio` reproduce y repite solo ese tramo.
- Etiqueta: `Marquee Start: 9 2 2 1`, `End: 10 3 4 1`, `Length: 1 1 2 0`.
- Con la automatización visible (`A`), **doble clic dentro de la selección** crea dos puntos en cada borde. El tramo central se arrastra arriba o abajo.
- Al arrastrar: tramo y puntos blancos, línea guía vertical, etiqueta con `Position` y el parámetro. Cada punto muestra su valor (`100 %`, `46 %`). En reposo, línea naranja.
- Doble clic en un punto lo borra. Al quitar el inferior derecho queda una rampa recta.
- Código: está relacionado con los fallos 2 y 3 de `fallos.md` (mover puntos y tramos). Conviene hacerlo todo junto.

### 18. Loop en pads (`d-0730`)
- Al arrastrar un audio a la zona de cabeceras sale `Create New Track using:` con Quick Sampler (Original), Quick Sampler (Optimized), Drum Machine Designer, Sample Alchemy y Sampler (Zone Per Note). La fila bajo el cursor se ilumina en azul.
- **Drum Machine Designer:** ventana con 4 × 4 pads, numerados desde abajo a la izquierda. Cada pad: icono, número, nombre y nota con su tipo (`C1 - KICK 1`, `E1 - SNARE 2`). Al pasar el cursor salen `M`, `S`, altavoz y salida. Botones Kit Controls y Pad Controls.
- Un pad elegido abre Q-Sampler Main y Q-Sampler Detail: modos Classic, **One Shot**, Slice y Recorder, onda con el trozo marcado, Snap Zero-X, Root Key, Playback Forward y Follow Tempo.
- Se toca con los pads o con el teclado MIDI.
- Código: Ardour detecta transitorios, pero no trae un sampler donde repartir los trozos. Es la función más costosa. Antes hay que decidir si entra: hasta ahora los samples estaban fuera del alcance.
- **Escrito** (`logic_sampler.cc`): clic derecho en una región de audio, `Convert to New Sampler Track`. La corta por sus golpes (64 trozos como mucho), pone cada uno en una tecla desde C1 en un SoundFont dentro del proyecto (`samplers/`), lo carga en ACE Fluid Synth y crea la región MIDI. La original queda silenciada. Faltan la ventana de 4 × 4 pads y arrastrar a las cabeceras.

### 19. Panorama (`d-0780`, `d-0808`)
- `⌃` clic en la perilla: **Stereo Pan**, **Balance** ✓ y **Binaural Panner**.
- **Balance:** arco verde corto desde el centro. Solo baja un lado.
- **Stereo Pan:** el arco muestra el ancho, con una marca blanca en cada extremo. Arrastrar un extremo lo estrecha; arrastrar el centro lo mueve entero.
- `⌘` clic invierte izquierda y derecha: el arco pasa a **naranja**.
- Código: Ardour tiene control de ancho (`pan_width_control`), y un ancho negativo son canales invertidos. La tira de canal solo dibuja `pan_azimuth_control`. Binaural no existe.

---

## 3. Teclas en Windows (propuesta)

`⌃⌘` no tiene equivalente directo. Uso `Ctrl+Shift` para las tres de secciones porque así solo se pisan atajos heredados de Ardour; con `Ctrl+Alt+X` se perdería el de pista MIDI externa.

| Acción | Propuesta | Qué hay ahora en esa tecla |
|---|---|---|
| Mostrar menús | `Alt+M` | libre |
| Project Settings | `Alt+P` | Note Pad: moverlo a `Ctrl+Alt+P` |
| Repetir / cortar sección / insertar silencio | `Ctrl+Shift+R` / `X` / `I` | rango desde regiones / mover sección / invertir selección |
| Capture as Recording | `Shift+R` | libre |
| Misma posición | `Shift+P` | propiedades del editor |
| Invertir selección | `Shift+I` | solo en las notas de Ardour |
| Silenciar regiones | `Ctrl+M`, además de `M` | silenciar monitor |
| Elegir silenciadas | `Shift+M` | libre |
| Unir / unir pistas | `J` / `Ctrl+J` | recortar inicio / consolidar rango |
| Remove Silence | `Alt+X` | libre; `Ctrl+X` es Cortar |

**Flex y Browser:** la autora activa Flex con `F`, como dice `mecanicas-logic.md` (`B` Browser, `Y` Smart Controls, `F` Flex). OpenLogic usa hoy `F` para Browser y `B` para Smart Controls. Cambiarlo arregla también el fallo grave de la tecla `Y`.

---

## 4. Animaciones medidas

Comparación fotograma a fotograma a 30 por segundo: error de ±33 ms. Es la medida más completa hasta ahora y **corrige dos datos de `video-logic13.md`**.

| Elemento | Qué hace | ms | Minuto |
|---|---|---|---|
| Aviso (Flex), abrir | **crece desde pequeño**, se pasa un poco de tamaño y se asienta; aparece a la vez de transparente a opaco | ~270 | 10:05 |
| Aviso, cerrar | visto desaparecer de golpe, sin fundido | 1 fotograma | 10:07 |
| Menú, abrir | entero, sin escala | 1 fotograma | 4:00, 10:12 |
| Submenú, cambiar de fila | el viejo desaparece al salir de la fila; el nuevo tarda en llegar ~200 | – | 4:02 |
| Menú, elegir | la fila **parpadea una vez**: se apaga ~70 y se enciende ~100; después se funde todo, con la fila aún azul | ~70 + 100 + 150 | 4:06 |
| Project Settings, cerrar | fundido corto | ~100 | 1:19 |
| Etiqueta de ayuda, soltar | se queda y se funde despacio | ~270 | 11:33 |
| Repetir, cortar, insertar, capturar | de golpe | 1 fotograma | 2:00, 2:23, 2:47, 3:25 |
| Desplegar tomas | de golpe | 1 fotograma | 4:24 |
| Editor, abrir y cerrar | de golpe | 1 fotograma | 8:33, 8:45 |
| Remove Silence, abrir y cerrar | de golpe | 1 fotograma | 7:37, 7:46 |
| Browser y Mixer, abrir | de golpe | 1 fotograma | 9:51, 12:53 |
| Automatización (`A`) | cabeceras y curva aparecen al momento; las filas terminan de recolocarse | ~100 | 11:18 |
| `M` por solo ajeno | alterna turquesa y vacío. Irregular: unos 730 por estado y más tarde unos 420; causa sin averiguar. En `videos-logic11.md` se midieron ~745 estables | – | 3:27 |

**Decidido después:** el usuario prefiere estos tiempos a los del iPad. Falta por programar el fundido de la etiqueta de ayuda y la espera de ~200 ms del submenú.

Avisos de lectura: el puntero rojo, las flechas, los acercamientos y los textos grandes (`CTRL + M`) son montaje de la autora, no de Logic.

---

## 5. Otros detalles vistos

- **Cursores:** mano con el dedo al arrastrar el ancla; flechas arriba y abajo sobre el tramo de automatización; cruz de cuatro flechas sobre un punto; cruz fina para Marquee; flechas a los lados en el borde de una región.
- **Aviso:** vidrio azul oscuro que deja ver el fondo desenfocado, icono de Logic arriba a la izquierda, texto alineado a la izquierda y botones redondeados del mismo ancho.
- **Menús:** los de la barra de macOS son claros; los de Logic, oscuros. Los títulos de grupo (`Cycle Off`, `Cycle On`, `Replace`) van en gris y no se pueden elegir.
- **Regiones:** la elegida lleva la franja muy clara; en Solo, franja dorada; fuera de Solo, gris con el nombre de color. Dos anillos junto al nombre marcan un loop y un círculo, audio normal.
- **Browser:** el botón de enlace y el de añadir pista son azules si están activos. Abajo, vista previa con play, onda y `75 bpm · 1 Bar · F♯m`; después `Sorted by: Relevance`, altavoz y `···`. Contadores rojos en Sound Library y carpetas.
- **Piano Roll:** arriba a la izquierda dice el acorde elegido: `9 Notes (F♯mmaj7(9,11))`.
- **Inspector:** con varias regiones, `Region: 247 selected`; sin ninguna, `Region Defaults: MIDI`.
- **Mixer:** filas Setting, Gain Reduction, EQ, MIDI FX, Input, Audio FX, Sends, Output, Group, Automation, Track Icon, Pan, dB, faders, Mute/Solo y Name. Barra: Edit, Options, View, Sends on Faders; vistas Single, Tracks y All.
- **Cabecera con Flex:** segunda fila con el modo (`Flex Pitch`). Con automatización: botón azul `Track`, `Read` verde y parámetro (`Volume`) amarillo; en naranja el que no es de fábrica (`Smoothing`).

---

## 6. Orden propuesto

| Bloque | Contenido | Por qué ahí | Esfuerzo |
|---|---|---|---|
| 1 | LCD reducido, menús ocultos, título, orden de botones | lo pidió el usuario y es lo más visible | Medio |
| 2 | Teclas del apartado 3 y fallo de la `Y` | pequeño y mejora todo | Bajo |
| 3 | Secciones del ciclo, elegir silenciadas, unir, misma posición | el motor casi está | Medio |
| 4 | Remove Silence, Stereo Pan, ventana Project Settings con Chase | motor hecho, falta la interfaz | Medio |
| 5 | Marquee en automatización y fallos 2 y 3 | mismo código | Medio |
| 6 | Capture as Recording y tomas | función nueva en el motor | Alto |
| 7 | Editor File con ancla | editor nuevo | Alto |
| 8 | Audio a MIDI | depende de la calidad del analizador | Alto |
| 9 | Loop en pads | necesita un sampler; decidir antes | Muy alto |

## 7. Sin ver o sin confirmar

- El criterio exacto de `⇧P` y qué hace `⌘J` con audio.
- El dibujo del marcador de Anchor: no se distingue al ampliar.
- El significado del punto del LCD.
- El cierre del menú de panorama y el efecto visual al pulsar un botón: el video no deja medirlos.
- El principio del menú Record y Overlapping Audio en Replace.
- El libro que enseña la autora tiene más trucos; no se copiaron, solo se documenta lo que demuestra.
