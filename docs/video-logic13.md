# Logic 13 en movimiento: apuntes medidos

Fuentes (24-12-2026): **A** = youtu.be/rhcWBnBYVHQ (Oliver Reyes, 15:30) · **B** = youtu.be/TJGHTv8WMBc (Chris Sangster, 23:26) · **C** = dos capturas del usuario. Fotogramas en `referencias/logic13/video/`.

Método: comparación fotograma a fotograma cada 1/30 s. Error de ±33 ms; lo que ocurre «en un fotograma» tarda 33 ms o menos. Son grabaciones de pantalla: no se puede medir más fino.

> **Corregido el 25-12-2026** con un tercer video (`video-workflow-seids.md`, apartado 4): los avisos sí crecen con un pequeño rebote al abrirse, y la fila elegida de un menú sí parpadea una vez antes del fundido.

## Regla general

**Logic casi no anima.** Todo lo que cambia la distribución de la ventana es instantáneo. Solo se funden las cosas que flotan (menús al cerrar, diálogos, el velo). Nada rebota, crece ni se desliza.

## Tiempos

| Elemento | Qué hace | Medido | Fuente |
|---|---|---|---|
| Browser, abrir / cerrar | Aparece entero; empuja inspector y pistas a la derecha, sin deslizarse. La lista se rellena ~70 ms después | 1 fotograma | A 1:54, 2:59; B 13:22 (`B`) |
| Editor / Smart Tempo, abrir / cerrar | Igual: la zona de pistas encoge de golpe | 1 fotograma | A 4:43 |
| Pestaña del editor (Track, File, Smart Tempo) | Cambia de golpe | 1 fotograma | A 4:47 |
| Categoría del Browser | Cambia de golpe | 1 fotograma | A 3:06 |
| Menú contextual, abrir | Aparece entero y opaco, sin escala | 1 fotograma | A 3:25 |
| Menú, elegir | **Sin parpadeo.** Todo el menú se funde con el elemento aún iluminado | 130–170 | A 3:27 |
| Diálogo, abrir | Fundido del diálogo y del velo a la vez, sin escala | ~170 | A 3:27 |
| Diálogo, cerrar | Fundido de los dos | ~230 | A 3:37 |
| Pila creada | Las pistas aparecen todas a la vez | 1 fotograma | A 3:37 |
| `F` ampliar a la selección / volver | Salto, sin recorrido | 1–4 fotogramas | B 13:29–13:37 |
| `A` automatización | Aparece de golpe; la onda se oscurece | 1 fotograma | B 13:35 |
| Ampliar con los dedos | Sigue al gesto, sin inercia; el borde izquierdo no se mueve | directo | A 4:14–4:39 |

No se ve en los vídeos: Quick Swipe, grabación, arrastre de regiones en marcha (solo la captura fija C), ventanas de plug-in al abrir. Ahí se mantiene el criterio propio de `animaciones.md`, aplicando la regla general.

## Arrastrar una región (C)

- Dos líneas verticales blancas de 1 px, en el inicio y en el final de la región, de la regla al fondo.
- La región original sigue en su sitio hasta soltar; se mueve una copia.
- Cuadro debajo de la región, centrado, con pico hacia arriba: `Move Region:` / `Position: 4 4 3 1  +3 3 2 0` / `Length: 1 0 3 239` / `Track: 3 Audio 2`. Fondo casi negro, borde gris fino, texto de 11.
- Etiquetas gris claro alineadas a la derecha. Lo que está cambiando (posición y diferencia) en blanco; lo demás en amarillo pálido.
- Zona vacía: `Drag regions here to create instrument tracks.` bajo las cabeceras y `Drag regions here to create audio tracks.` bajo las regiones, en gris apagado.

## Cabecera de pista según la altura

| Altura | Disposición | Fuente |
|---|---|---|
| ~33 | Una fila: número, icono pequeño, `M S`, `R I`, nombre, punto al final. Sin volumen | B 13:26 |
| ~48–58 | Dos filas: nombre arriba; debajo `M S R I`, volumen y **perilla de panorama** a la derecha | A 3:25, B 13:44 |
| ~160 | Nombre y botones arriba; **icono grande** centrado debajo | C |

- Color de pista: tira estrecha a la izquierda del número (B), o franja ancha con el número encima (A). Es opción de cabecera.
- `M` silenciada por un solo ajeno: letra turquesa. `R` atenuada en rojo en la pista elegida.
- Pilas: flecha, icono sobre recuadro; las hijas llevan una franja gris de 9 a la izquierda.
- Región elegida: franja del nombre muy clara con texto oscuro. Con solo: franja amarilla. Fuera de solo: gris.

## Enfoque

El panel activo lleva un borde azul fino (`#3c6fa0` aprox.): Browser en B 5:30, pistas en A 3:25.

## Choose a Project (B 15:05)

Ventana de 700 × 420, esquinas de ~16. Barra lateral de 135 (New Project, Recent, Live Loops Grids, Demo Projects, Project Templates, My Templates; abajo `Sound Library`). Título `Choose a Project`. Tarjetas de 100 × 66 gris azulado `#50565b` con `+` redondo; nombre debajo, elegido con borde y etiqueta azul. Fila `Details` plegable con la descripción. Pie: `Open an existing project…`, `Cancel`, `Choose` azul. Es **de color opaco**, sin velo.

## Create New Track (C)

Ventana de 429 × 292 en una captura de 783 (0,78 de su tamaño). Cuatro tarjetas de 99 × 105: `MIDI` verde, `Pattern` violeta, `Session Player` mostaza, `Audio` azul; círculo de 26 arriba, nombre y variantes como botones apilados (`Drummer`, `Bass Player`, `Keyboard Player` · `Mic or Line`, `Guitar or Bass`). La tarjeta elegida lleva borde de su color y la variante elegida se rellena con él.
Debajo, dos columnas: a la izquierda el estilo y las casillas `Use Default Chord Progression for New Regions`, `Open Browser`, `Open Editor`; a la derecha `Audio Output:` con su menú y `Device: … →`. Pie: `?`, `Number of tracks to create:` con campo enfocado, `Cancel`, `Create`.

## Otros detalles

- Menús contextuales: fondo casi opaco con las manchas de color del fondo, atajos en gris a la derecha.
- LCD: `BAR BEAT`, tempo con `KEEP`, compás y tono; ceros a la izquierda apagados.
- Plug-in: fila 1 encendido, preset y `Side Chain`; fila 2 flechas, `Compare`, `Copy Paste`, deshacer y `View: 75%`; pie con el nombre.
- Settings: iconos arriba, pestañas en cápsula y grupos separados por una línea.
