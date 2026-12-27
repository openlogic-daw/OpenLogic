# Lo que enseñó el usuario en pantalla (27-12-2026)

Siete minutos de pantalla con Logic Pro 13 (emulado, en español) y OpenLogic, uno al lado del otro. Vídeo sin sonido: lo que sigue es **lo que se ve**; el motivo por el que lo enseñó es una deducción mía. Capturas en `referencias/logic13-mac/`, números 60 a 68. «Por el código» = leído, no probado en el programa.

Los nombres en inglés marcados con (?) son traducción mía: comprobarlos antes de usarlos.

> **27-12-2026, después:** los nueve puntos del resumen están compilados y vistos funcionar en una copia del proyecto. Lo que dice la columna «OpenLogic hoy» es de antes. Qué falta de cada uno, en `pendientes.md`.

## Resumen

| # | Qué | OpenLogic hoy | Seguridad |
|---|---|---|---|
| 1 | La región crece con el cabezal al grabar audio | Tarda casi 3 s en salir y avanza a saltos | Visto y medido |
| 2 | Clic derecho bajo las cabeceras: menú | Abre Create New Track | Visto, y por el código |
| 3 | Repetir una región arrastrando su borde | No existe; solo Loop On/Off | Por el código |
| 4 | Free Tempo Recording y su diálogo | No existe | Por el código |
| 5 | Botón Flashback Capture en la barra | La orden existe, no se encontró el botón | Por el código |
| 6 | Ventana pequeña: lo que no cabe pasa a `»` y `…` | No hay nada parecido | Por el código |
| 7 | Menú de una nota en el Piano Roll | Mucho más corto | Por el código |
| 8 | Teclado del Piano Roll: tecla gris, punto y selección al arrastrar | Solo suena al arrastrar | Por el código |
| 9 | Etiqueta al mover o estirar una nota | Existe, con diferencias | Por el código |

## 1. Grabar audio [66]
Lo más llamativo. El usuario grabó en los dos programas, uno detrás de otro.

| | Logic | OpenLogic |
|---|---|---|
| Sale la región roja | Al momento | Unos 2,9 s después de empezar |
| Distancia al cabezal | 2–5 px, unos 0,1–0,2 s | Hasta 261 px, unos 2,8 s |
| Avance | Continuo | Un salto cada 2,7 s |
| Color del fondo | `#731817` | `#ad262a` |
| Al parar | Nombre definitivo y seleccionada | 0,5 s con el nombre `Take2_Audio 1-1.1` y sin seleccionar |

**Causa (por el código):** `AudioStreamView::update_rec_regions` alarga la región solo cuando llegan picos nuevos (`PeakRangeReady`), y esos salen al escribir en disco, por bloques. Además pone el rectángulo rojo en la misma longitud, y pisa a `StreamView::update_rec_box`, que sí sigue al cabezal.

**Arreglo propuesto:** que el fondo rojo lo lleve siempre `update_rec_box` y los picos rellenen la onda por detrás. Para que la onda también vaya al día hay que calcular los picos de lo que aún está en memoria: **no** bajar el bloque de disco, que arriesga cortes al grabar.

**El nombre provisional:** `Takes` espera 6 pasos (`settle = 6`) antes de renombrar y seleccionar. Mientras, ocultar el nombre o poner ya el de la pista.

Otras cosas de Logic al grabar:
- El LCD tiñe los números de rosa y el cabezal es rojo oscuro.
- Con Cycle, al dar la vuelta la primera pasada queda como región azul y la nueva empieza encima en rojo.
- Las regiones se llaman como el proyecto: `Sin título_3 #01`, `#02`.
- La vista no se movió al pasar el cabezal de la mitad. En OpenLogic el cabezal se queda fijo a un tercio y corre la pista. Es lo que hace Scroll in Play, que por el código viene apagado (`editor.cc`, `stationary-playhead`): **mirar si estaba encendido en ese proyecto**.

## 2. Clic derecho bajo las cabeceras [60]
Es el hueco vacío de la columna de cabeceras. Menú de Logic:

New Audio Track `⌥⌘A` · New Software Instrument Track `⌥⌘S` · New Session Player SI Track… (?) `⌥⌘P` · New External MIDI Track `⌥⌘X` | Delete Unused Tracks `⇧⌘⌫` | Show All Tracks (?) `⌃⇧H` (gris) · Toggle Hide View (?) `H` | Track Header Components ▸ · Configure Track Header… `⌥T` · Save as User Defaults (?) · Apply User Defaults (?) · Revert to Defaults (?)

New Audio Track la crea **sin preguntar**, debajo de la elegida, y la deja seleccionada.

OpenLogic: `Editor::edit_controls_button_event` llama a `add_route ()` con el botón derecho. Hay que separarlo del doble clic. Casi todas las órdenes ya están en `logic_menu.cc`; faltan las tres de valores de usuario.

## 3. Repetir arrastrando el borde [61]
- En la **parte de arriba del borde derecho** el cursor cambia a un corchete con una flecha circular. Más abajo es el de recortar.
- Con la pista baja solo salió el de recortar; el usuario tuvo que hacerla más alta.
- Al arrastrar salen las copias en vivo, con una muesca arriba y abajo en cada unión y las notas más apagadas. Una línea vertical baja desde el borde.
- Etiqueta debajo: **Loop Stop:** (?) `7 1 1 1` / **Repetitions:** (?) `5 +`. El `+` acompaña siempre al número. Si no llega a repetir: **Loop Off** (?).
- El final puede caer a mitad de una copia: se probó en `11 3`.
- El cursor de repetir sale también sobre la cabecera de las copias. Pulsando en una (se vio en el compás 9) y arrastrando a la izquierda se acorta, hasta quitar el loop.

OpenLogic: `Logic::toggle_region_loop` repite, pero no hay cursor ni arrastre.

## 4. Free Tempo Recording [67, 68]
Botón del círculo punteado, al lado de Record. Al pulsarlo:
- Empieza a grabar en el sitio del cabezal. Se encienden Play, Record y el propio botón.
- El tempo del LCD desaparece y pone **FREE** (en español, LIBRE).
- La pista se pone **en solo ella misma**: S amarilla en su cabecera y sobre las cabeceras, regiones de las demás en gris y su M parpadeando.
- El metrónomo se apaga y Count In sigue encendido.
- Las regiones de la pista en solo llevan borde amarillo.

Al parar, hoja con la ventana oscurecida, **Free Tempo Recording**:
1. Aplicar el tempo de la región al proyecto (elegida)
2. Aplicar el tempo medio de la región al proyecto
3. Aplicar el tempo del proyecto a la región
4. No analizar el tempo de la región ni cambiar el del proyecto

Más *No volver a mostrar* y **Apply**. No hay Cancel. El vídeo acaba ahí: no se vio qué hace cada opción.

En OpenLogic ya está parte: `SmartTempo::detect` y `Editor::logic_recorded`.

## 5. Flashback Capture
Botón del cuadrado con un punto, a la derecha del anterior. Ayuda: *Flashback Capture* `⇧R`. Está apagado mientras no hay nada que recuperar. En OpenLogic, `Editor::logic_capture`.

## 6. Ventana pequeña [62, 63]
Logic **quita cosas y no encoge ninguna**. Al estrechar:

1. Tracks: Snap y Drag se recogen en un botón `…`. En el Piano Roll, también.
2. Barra: desaparecen el medidor, Replace, Tuner y Solo, y luego Count In, Metronome y Flashback Capture. Sale un `»` a la derecha.
3. Después se va el transporte entero. Quedan paneles, editores, LCD, dos listas y `»`.
4. El Browser pierde los textos de las categorías y deja los iconos.
5. Si ni así cabe, la zona de Tracks se corta por la derecha.

El menú de `»` lista lo que no cabe, con ✓ en lo encendido: Flashback Capture, Replace, Tuner, Solo, ✓ Count In, ✓ Metronome. Al ensanchar vuelve todo a su sitio.

En OpenLogic no se probó a estrechar la ventana: falta ver qué hace hoy.

## 7. Menú de una nota [64]
Definir como nota por omisión | Cut, Copy, Paste and Replace (?), Delete | Invert Selection, Select All Following (?), All Following of Same Pitch (?), Equal Subpositions, Same Articulation (?), Same Pitch, Same Note Name, Same Color (?) | Articulation ▸, seis de recortar finales y solapes (con hueco de 8 ticks o solape de 4) | Nudge de posición y de duración, a izquierda y derecha, Set Nudge Value To ▸ | Transpose +12, +1, −1, −12 | Region Colors, ✓ Velocity Colors, MIDI Channel Colors.

OpenLogic tiene: Select All, Cut, Copy, Paste, Quantize, Humanize, dos octavas y Delete. Muchas de las otras ya existen en el menú Edit (`PianoRoll::edit_menu`): es sobre todo juntarlas.

## 8. Teclado del Piano Roll
- La tecla pulsada se pone **gris con un punto negro**, siempre en el mismo sitio. Al soltar, el punto se apaga con un fundido.
- Las teclas de las notas elegidas van en **azul**; las negras, en azul oscuro.
- Pulsar una tecla elige sus notas. **Al arrastrar se van sumando** las de cada tecla por la que se pasa. Pulsar una sin notas quita la selección.
- El título se actualiza al soltar: *10 notas (Dommaj7(11,13))*.

OpenLogic elige solo las de la primera tecla (`on_button_press_event`), y al arrastrar únicamente hace sonar. La tecla pulsada sale en azul, igual que las elegidas. `chord_name` conoce nueve acordes: faltan los de novena, oncena y trecena.

## 9. Notas [65]
- Crear con el lápiz y seguir arrastrando cambia la duración desde el primer momento.
- La etiqueta sale **debajo de la nota**, con un pico hacia ella: Position, Length y Pitch (?), y a la derecha la diferencia (`+0 0 1 109`, `+4`). Lo que cambia va en blanco y lo que no, en amarillo.
- Al soltar, la etiqueta se apaga con un fundido.
- Queda la nota original apagada, la fila de destino se aclara y una línea vertical marca el inicio, o el final si se estira.

OpenLogic (`NoteGrid`) ya tiene la etiqueta, la nota apagada y la fila. Le faltan el pico, la diferencia de posición y duración, la línea vertical y el fundido, y le sobra el título *Move Note:*.

## 10. Pistas altas
La cabecera pone nombre y mandos arriba y el icono grande centrado debajo. OpenLogic ya tiene esta forma (`tall` en `logic_headers.cc`); **falta compararla con la imagen**. Al duplicar una pista, la nueva queda debajo, seleccionada.
