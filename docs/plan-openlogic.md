# Plan de OpenLogic

Escrito el 25-12-2026, tras ver Logic en el iPad (`logic-ipad.md`) y leer el código actual. **Programado, compilado y probado el 25-12-2026**; ver «Estado».

Reglas:
- Tras la compilación de las 18:50 el usuario pidió parar: no más código ni compilaciones hasta que lo pida.
- El iPad enseña el comportamiento; medidas, colores y tiempos salen de Logic 13 (`visual-logic13.md`, `video-logic13.md`).
- Interfaz en inglés, con los nombres de Logic. Los traducidos del iPad se comprueban antes de usarlos.
- Una fase cada vez: compilar, probar en el programa y pasar a la siguiente.

Las causas marcadas «por el código» se dedujeron leyéndolo; falta confirmarlas con el programa abierto.

## Estado (25-12-2026)
Las tablas de abajo describen el problema de partida; el trabajo está hecho salvo:
- **3.4 y 3.5, descartados:** en `31-grabando.png` Logic 13 deja el LCD normal al grabar. En Logic 11 el fondo sí se tiñe algo de rojo (`videos-logic11.md`).
- **5.5:** ya lo cubre la etiqueta de ayuda.
- **7.5:** probado, va fluido y se queda.

Arreglado además al probar:
- cierre inesperado al abrir un proyecto con tomas (`EditorsPanel::poll` recorría una lista ya destruida; el ayudante `held ()` evita ese patrón);
- la rueda del ratón dejaba de funcionar tras deslizar el panel (`gdkevents-win32.c`);
- Return y el botón de inicio van al compás 1 y siguen sonando;
- el botón Record graba al momento, antes solo armaba;
- pegar notas fuera de la región la alarga;
- la guía al arrastrar archivos sale también con los que vienen de otro programa (`watch_files`).

Lo que falla o queda sin probar: `fallos.md`.

## Fase 1: lo que hoy impide usarlo

| # | Qué pasa | Causa | Qué hacer | Dónde | Tamaño |
|---|---|---|---|---|---|
| 1.1 | Create New Track queda oscuro y sin responder | El velo se pone encima del diálogo | Arreglo **ya escrito, sin compilar ni probar**. Probarlo con proyecto nuevo, vacío y desde plantilla | `logic_dialogs.cc`, `Sheet::run` | Pequeño |
| 1.2 | El doble clic en una región MIDI puede no mostrar el Piano Roll | Por el código: abre el panel inferior, pero no elige los editores. Si lo último fue el Mixer, sale el Mixer | Elegir los editores antes de abrir el panel | `editor_selection.cc`, `maybe_edit_region_in_bottom_pane` | Pequeño |
| 1.3 | Sin región, el editor solo dice "Double-click a region to edit it here" | Por el código: `EditorsPanel::poll` solo mira regiones elegidas | Con una pista MIDI elegida, abrir el Piano Roll vacío: teclado, rejilla y herramientas | `logic_panels.cc`, `logic_editors.cc` | Mediano |
| 1.4 | No se puede escribir en una pista vacía | El lápiz exige una región | Crear la región en el compás de la primera nota, con el nombre de la pista, y alargarla por compases enteros. Región y nota en un solo paso de deshacer | `logic_editors.cc`, `NoteGrid::commit` | Mediano |

**Terminada cuando:** proyecto nuevo → pista de instrumento → `E` → lápiz → la nota suena, sin tener que saber ningún truco.

## Fase 2: Piano Roll

Ya tiene: mover, copiar, alargar por el borde, borrar, velocidad, pincel, recuadro, sonido al tocar, zoom y burbuja con la posición.

| # | Qué hacer | Tamaño |
|---|---|---|
| 2.1 | Regla y cuadrícula de todo el proyecto, no solo de la región: compases antes y después, más oscuros, y el cabezal visible también fuera | Mediano |
| 2.2 | **Cuantizar sin perder la posición original.** Hoy `quantize` reescribe el inicio de cada nota: pasar por 1/1 y volver a 1/8 las deja amontonadas. Guardar el inicio tocado y calcular siempre desde él | Grande |
| 2.3 | Con 2.2 hecho: aplicar al elegir el valor, y mover las notas en vivo con Strength y Swing. Strength a 0 devuelve lo tocado | Pequeño |
| 2.4 | Swing por debajo de 50 y por encima de 75, que es el tope actual. En el iPad se vieron 5 y 89 | Pequeño |
| 2.5 | Más valores de cuantización: de 1/1 a 1/64 y tresillos | Pequeño |
| 2.6 | Sombra en el sitio original y línea guía vertical al mover una nota | Pequeño |
| 2.7 | Menú Snap propio del editor, con Automatic según el zoom. Hoy el paso depende del zoom, pero no se puede elegir | Mediano |
| 2.8 | Menús Edit y Functions: añadir cortar, copiar y pegar | Mediano |

2.2 es lo más delicado: hay que decidir qué pasa al mover a mano una nota ya cuantizada (propuesta: su nueva posición pasa a ser la original) y guardarlo en el proyecto sin romper los existentes.

## Fase 3: reproducir y grabar

| # | Qué hacer | Tamaño |
|---|---|---|
| 3.1 | **Scroll in Play:** cabezal fijo y contenido que se desplaza. Ardour ya lo tiene, fijo en el centro; ponerlo a un tercio. Opción en el menú View, para pistas y Piano Roll. Hoy la vista salta de página | Mediano |
| 3.2 | Pistas y Piano Roll siguen al cabezal por separado. Ya hay dos botones; comprobar que no se afectan | Pequeño |
| 3.3 | **Metrónomo animado** (petición expresa): en cada golpe se rellena de blanco, se desvanece y la aguja pasa al otro lado con un fundido. Solo encendido y en marcha | Mediano |
| 3.4 | Al grabar, LCD completo en rojo: fondo, números e In. Hoy solo cambia la línea de progreso | Pequeño |
| 3.5 | Con Solo, números del LCD en amarillo. El cabezal ya lo hace | Pequeño |
| 3.6 | Notas en vivo dentro de la región roja al grabar: comprobar cómo sale hoy | Por ver |

3.4 y 3.5 se vieron en el iPad: contrastarlos con las capturas de Logic 13 antes de cambiar el LCD.

## Fase 4: pistas, regiones y automatización

| # | Qué hacer | Tamaño |
|---|---|---|
| 4.1 | Pista silenciada: región gris y botón M celeste. El código ya lo prevé; comprobar que también ocurre con el Mute de la pista, no solo con el de la región | Por ver |
| 4.2 | Soltar un audio en los compases: pista nueva con su nombre y la región en ese compás. Ardour admite soltar archivos; probar el resultado y añadir la guía al arrastrar | Mediano |
| 4.3 | Automatización: al arrastrar un punto, blancos él y sus dos tramos, globo con el valor y línea guía | Mediano |
| 4.4 | Fader y valor de la cabecera siguen la curva al reproducir: comprobar | Por ver |
| 4.5 | Selector de icono de pista por categorías, con iconos propios o libres; los de Apple no se copian | Mediano |

## Fase 5: Mixer y plug-ins

| # | Qué hacer | Tamaño |
|---|---|---|
| 5.1 | Tira con un medidor pequeño por canal, para verlos todos y saltar a uno. Es del iPad: opcional | Mediano |
| 5.2 | EQ: al elegir una banda, punto con halo, relleno de su color y franja vertical; Frequency, Gain y Q abajo | Mediano |
| 5.3 | EQ: espectro en vivo detrás de la curva, con botón Analyzer | Grande |
| 5.4 | EQ de 8 bandas. El de Ardour tiene 6, sin cortes de graves y agudos: hace falta otro procesador | Grande |
| 5.5 | Al mover una perilla, su etiqueta enseña el valor y luego vuelve el nombre: comprobar en Logic 13 | Pequeño |

El cambio de orden importa: 5.4 antes que 5.3, para no dibujar el espectro dos veces.

## Fase 6: Live Loops

| # | Qué hacer | Tamaño |
|---|---|---|
| 6.1 | Avisar cuando una pista no suena porque manda la cuadrícula: regiones en gris y un texto claro al pasar por el botón. En el iPad esto confundió al usuario | Mediano |
| 6.2 | Celda grabando en rojo y sonando con el avance en círculo: comparar con lo que ya hay | Por ver |

## Fase 7: movimiento como en el iPad (decidido)

Hoy los menús siguen a Logic 13 de Mac: abren de golpe y cierran con un fundido de 150 ms. **El usuario eligió el movimiento del iPad para menús y rebotes** (25-12-2026). Los tiempos están en `logic-ipad.md`, «Animaciones medidas». Medidas, colores y nombres siguen saliendo de Logic 13.

| # | Qué hacer | Tamaño |
|---|---|---|
| 7.1 | Menús y submenús: crecer desde el punto donde se hizo clic en unos 160 ms, con el desenfoque aumentando a la vez y un rebote del 1-2 %; cerrar en 110 ms. La acción se aplica al empezar a cerrar, no al terminar | Grande |
| 7.2 | Pastilla que se desliza con el ratón en vez de saltar de fila | Mediano |
| 7.3 | Brillo del vidrio bajo el puntero al pulsar | Mediano |
| 7.4 | Rebote al pasarse del final en listas y Piano Roll | Mediano |
| 7.5 | Panel inferior deslizándose en unos 250 ms | Grande |

- **Cómo hacer 7.1:** al cerrar, `logic_glass.cc` ya saca una foto del menú, la pone en una ventana aparte y la funde. Usar la misma idea al abrir: crece la foto y, al terminar, aparece el menú real. Así GTK no recoloca el menú en cada fotograma. Hace falta transparencia por píxel en esa ventana; probarlo primero.
- Los clics deben valer desde el primer fotograma, sin esperar a la animación.
- El vidrio actual es una foto del fondo hecha al abrir. Sirve para 7.1 a 7.3, pero no refleja lo que cambie detrás.
- 7.5 obliga a redibujar todas las pistas en cada fotograma: es lo que más puede ir a tirones. Probarlo aparte y descartarlo si no va fluido.
- Estirar el menú como goma no tiene sentido con ratón: fuera.

## Lo que se deja fuera
- Teclado y pads en pantalla a media ventana, y los cambios de Logic para ventanas estrechas: son para pantalla táctil.
- Sonidos, loops, dibujos e iconos de Apple.
- Sample Alchemy, Quick Sampler y Drum Machine Designer: serían instrumentos enteros. Se cubren con VST.

## Orden recomendado
1. **Fase 1 completa.** Arregla justo los dos fallos que encontró el usuario.
2. **7.1, 7.2 y 7.4.** Los menús y rebotes que pidió el usuario.
3. **2.1, 2.2 y 2.3.** Es lo que más se nota al componer.
4. **3.1 y 3.3.**
5. El resto, en el orden de las tablas.

## Falta ver en Logic
La lista está al final de `logic-ipad.md`. Ninguna bloquea las fases 1 a 3.

## Siguiente etapa: workflow del video de SEIDS (barra superior escrita, sin compilar)

Pedida el 25-12-2026. La barra superior reducida, los menús ocultos (`Alt+M`) y el título del proyecto están en el código, **sin compilar ni probar**. Los 19 trucos siguen pendientes, con su estado y orden propuesto: `video-workflow-seids.md`.
El punto 3.5 (LCD amarillo con Solo) deja de estar descartado: ese video lo muestra en Logic de Mac.

## Pantalla de carga (escrita, sin compilar)

Documentada el 25-12-2026 a partir de Logic 11.0.1: tarjeta de inicio, ventanita de progreso, medidas y qué cambiar en `splash.cc`. Está en `pantalla-de-carga.md`.

## Videos de Logic 11 (26-12-2026)

Analizados en `videos-logic11.md`. Ideas para el código en su apartado 14; lo que falta por ver, en el 15.
