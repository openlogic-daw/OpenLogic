# Especificación visual de Logic Pro 13

> Radios, bordes, vidrio y sombras medidos: `detalle-fino-logic13.md`, que manda si hay contradicción.

Medido el 23-12-2026 sobre las 20 capturas de `referencias/logic13/`. "Cap. 2" significa `2.webp`.
Los colores están en `docs/paleta-logic13.json` y se pueden volver a medir con `herramientas/medir.py`.

**Precisión:** casi todas las capturas vienen de vídeo comprimido, así que un color puede variar unas pocas unidades. Los tamaños están en píxeles de una captura de 1920 de ancho; valen como proporciones, no como puntos exactos de macOS.

---

## 1. Carácter general

- Tema oscuro único. No sigue al sistema ni permite cambiar el tono (CDM).
- Paneles casi neutros y muy próximos entre sí; el color lo ponen las regiones y los estados activos.
- Botones agrupados en cápsulas con borde fino. Los menús flotantes son translúcidos.
- Texto blanco para lo activo, gris para etiquetas y casi invisible para ranuras vacías.
- Un borde azul fino rodea el panel que tiene el foco del teclado.

## 2. Estructura de la ventana

| Zona | Posición | Origen |
|---|---|---|
| Título de la ventana | y 30-60 | Cap. 2 |
| Barra de control | y 60-115 | Cap. 2 |
| Barra de menús de pistas | y 118-157 | Cap. 2 |
| Regla | y 158-198 | Cap. 2 |
| Pistas globales, si se muestran | y 198-347 | Cap. 2 |
| Inspector | 236 de ancho, dos canales de 118 | Cap. 2 |
| Cabeceras de pista | unos 492 de ancho, ajustable (336 en cap. 11) | Cap. 2, 11 |
| Explorador | 520 de ancho; compacto, 278 | Cap. 3, 9 |
| Editor inferior | desde y 600, ajustable | Cap. 8 |

**Orden de izquierda a derecha:** Explorador, Inspector, cabeceras, línea de tiempo. A la derecha se abren listas, notas y archivos.
El editor inferior no pasa por debajo del Inspector: empieza a su derecha (cap. 8 y 12). El mezclador se comporta igual con el Explorador (cap. 19).

## 3. Barra de control

De izquierda a derecha:

1. **Paneles:** Explorador, Inspector, Ayuda rápida, Barra de herramientas
2. **Área inferior:** Editor (lápiz), Smart Controls (perilla), Mezclador (faders)
3. **Transporte:** retroceder, avanzar, ir al inicio o detener, reproducir, grabar, ciclo. Opcionales: capturar grabación y otros
4. **LCD**
5. **Modos:** reemplazar, latencia baja, afinador, solo
6. **Cuenta previa (1234) y metrónomo**
7. **Volumen maestro** con medidor dentro del mismo control
8. **Derecha:** listas, notas, archivos y asistente

Los botones son configurables: las capturas de cada usuario muestran combinaciones distintas.

| Estado | Color |
|---|---|
| Panel abierto | círculo gris `#4f5457` |
| Reproduciendo | verde `#0e743a` |
| Grabar | rojo `#ff3b3b` |
| Ciclo | dorado `#917305` |
| Cuenta previa y metrónomo | violeta `#6a2ca6` |

### LCD
- Fondo `#101012`, esquinas redondeadas y flecha para cambiar de vista.
- **Simple** (cap. 10, 16): compás y tiempo grandes, tempo, compás y tonalidad.
- **Completo** (cap. 2, 13): SMPTE y posición, localizadores, tempo, compás y división, entrada y salida MIDI, CPU y disco.
- Los ceros a la izquierda se ven atenuados. Una línea inferior muestra la posición dentro del proyecto.

## 4. Barra de menús de pistas

`Edición`, `Funciones`, `Visualización` · Live Loops / Pistas · Automatización / Flex · Catch · herramienta principal y herramienta `⌘` · Ajustar (interruptor + valor) · Arrastrar · zoom de onda · autozoom vertical y horizontal · zoom vertical y horizontal.

- Activo: azul `#025ca1`.
- Si no hay espacio, Ajustar y Arrastrar se esconden tras `…` (cap. 3).
- Segunda fila: añadir pista, duplicar pista, `H` naranja si hay pistas ocultas y `S` dorado si hay algún solo.

## 5. Regla y pistas globales

- Zona normal `#161616`. Ciclo activo: banda dorada `#907501` en la mitad superior.
- El resto de la banda del ciclo lleva rayas diagonales.
- Globales: Arreglo, Marcador, Tempo, Compás y Acorde; cada una tiene un `+` a la derecha. El tempo se dibuja como línea azul.
- Los acordes también se ven en la regla cuando las globales están ocultas (cap. 1, 12).
- Cabezal: línea clara de 1 px con tirador. **Se vuelve dorado cuando hay un solo activo** (cap. 7, 10).

## 6. Cabecera de pista

De izquierda a derecha: franja de color con el número (24 px) · flecha si es una pila · icono teñido del color de la pista · nombre · `M|S` · `R|I` · Flex · volumen con medidor · panorama.

El diseño depende de la altura:

| Altura de fila | Diseño | Origen |
|---|---|---|
| 19 | Icono mínimo, botones y nombre en una línea; sin volumen | Cap. 6 |
| 44-51 | Una línea: botones, nombre, volumen | Cap. 2, 4 |
| 54-61 | Dos líneas: nombre arriba, botones y volumen debajo, con panorama | Cap. 10, 12 |

El ancho y las opciones "Configurar cabecera" también influyen. Botones opcionales vistos: encendido, bloqueo y congelar (cap. 13, 16).

| Botón | Activo |
|---|---|
| `M` | turquesa `#157183` |
| `S` | dorado `#947108` |
| `R` | letra roja al estar armada; fondo rojo intermitente (cap. 4 y 5) |
| `I` | letra naranja |

**Mute implícito:** al poner una pista en solo, la `M` de las demás parpadea: letra turquesa o botón vacío (detalle en la sección 21).
**Fila seleccionada:** `#383838`, frente al normal `#222222`.

### Pilas
- La principal lleva flecha y un fondo propio tras el icono.
- Las subpistas se sangran unos 35 px, dentro de un contorno redondeado.
- Abierta: su fila muestra el nombre repetido en la línea de tiempo y **toda la zona se tiñe** con el color de la pila, muy oscurecido (violeta `#1b111f`, marrón `#241e19`).
- Cerrada: muestra un resumen de las regiones, con `*` delante del nombre (cap. 9).

## 7. Regiones

- Esquinas redondeadas pequeñas, nombre arriba a la izquierda y contenido en un tono claro del mismo color.
- El audio muestra la forma de onda; MIDI, líneas; los patrones, una rejilla de puntos.
- Junto al nombre: dos círculos enlazados para estéreo, uno para mono y un símbolo de bucle.
- Los fundidos se dibujan como triángulos sobre la región (cap. 10).

| Estado | Aspecto |
|---|---|
| Normal | color de la pista |
| Seleccionada | cuerpo igual, **franja de título muy clara** (`#b7f2fe` en cian) con texto oscuro y borde claro |
| Muda o excluida por un solo | cuerpo gris `#404040`; **el color queda solo en el nombre** |
| Carpeta de tomas | flecha, letra o número de la toma e icono de composición antes del nombre (cap. 9) |

## 8. Inspector

- **Pasaje (región):** General, Cuantizar, Fundidos, Detalles. Secciones plegables; cambian según sea audio o MIDI.
- **Pista:** color, icono, tipo de región, entrada y canal MIDI, retardo (cap. 17).
- **Dos canales:** la pista y su destino. En una pista enviada a `Bus 4`, el segundo canal es ese bus, no siempre la salida general (cap. 3, 10).

### Orden del canal
Ajuste · reducción de ganancia · curva de EQ · efectos MIDI · instrumento o entrada · efectos de audio · envíos con perilla · salida · grupo · automatización · panorama · volumen y pico · fader y medidor · `R I` o `Bnc` · `M S` · nombre.

| Elemento | Color |
|---|---|
| Instrumento | verde `#007118` |
| Efectos y envíos | azul `#0259a7` |
| Automatización Read | letra verde sobre gris; fondo verde `#007136` en algunos canales |
| Ranura vacía | `#333333` con texto casi invisible |

- Los VST de terceros aparecen igual que los propios, con el nombre recortado (cap. 9, 10, 13).
- Dos escalas distintas: la del fader y la del medidor (0 a 60).
- La perilla de panorama dibuja un arco verde y muestra el valor.

## 9. Mezclador

- Barra: `Edit`, `Options`, `View` · Sends on Faders · `Single / Tracks / All` · filtros por tipo de canal · canal estrecho o ancho.
- Canales de unos 63 px en cap. 19 (ventana de 1372). Etiquetas de fila a la izquierda.
- Nombre abajo **sobre el color de la pista**, en una o dos líneas.
- Medidor verde que pasa a amarillo y naranja cerca de 0. Canal seleccionado `#414141`.
- Una flecha bajo `S` abre la pila dentro del mezclador.

## 10. Live Loops

- Se puede ver solo la rejilla, solo las pistas o ambas (cap. 18, 19).
- **Filas = pistas. Columnas = escenas**, con su botón de disparo abajo.
- Las celdas dibujan el contenido en círculo. La que suena se marca con un sector.
- Una columna separadora decide si suena la celda o la pista. Quantize Start arriba.

## 11. Step Sequencer

- Panel inferior (cap. 8, 18). Filas de 25 px: flecha, icono, `M S`, nombre, dirección, desplazar, aleatorio y borrar.
- Paso activo `#5935dc`, inactivo `#1f172e`; los pasos ligados forman un bloque continuo.
- Las filas de automatización usan naranja `#d54800`.
- Modos: Activar/desactivar, Velocidad/valor y más. Cada fila se despliega en subfilas como Tie o Chance.

## 12. Explorador

- Vistas: Todo, Loops y one-shots, Instrumentos, Efectos, Preajustes de módulo, Biblioteca, Ubicaciones.
- Búsqueda, etiquetas y filtros; navegación por lista o compacta con iconos.
- **Vincular** sigue a la pista seleccionada; **Reemplazar** carga el patch al seleccionarlo.
- Un triángulo azul junto a una ranura del canal indica qué está mostrando el Explorador.

Para nosotros sirve como **navegador de plugins VST, preajustes y carpetas propias**, sin la biblioteca de Apple.

## 13. Menús flotantes

- Fondo gris translúcido y esquinas redondeadas; selección azul `#1451bd`.
- `T` abre las herramientas junto al cursor y muestra la tecla de cada una (cap. 17).

---

## 14. Fuera de alcance o prescindible

Biblioteca de sonidos de Apple, Splice, Session Players, Asistente con IA y separación de stems.
Play Surface es interesante, pero no prioritario.

## 15. Qué no muestran las capturas

| Falta | ¿Sirve el iPad? |
|---|---|
| Piano Roll | Resuelto con capturas de Logic 11.2 (sección 17) |
| Carpeta de tomas abierta y Quick Swipe | Sí para el gesto |
| Automatización sobre las pistas | Resuelto con capturas de Logic 13 (sección 22) |
| Smart Controls | Visto en Logic 13 en vivo (`logic13-en-vivo.md`, apartado 5) |
| Mezclador completo con inserciones | Resuelto con capturas de Logic 13 (sección 18) |
| Editor de audio, pestaña Archivo | Resuelto en `logic13-en-vivo.md`, apartado 6 |
| Ventana de un plugin con su cabecera | Resuelto con capturas de Logic 13 (sección 19) |
| Diálogo de nuevas pistas | Resuelto con capturas de Logic 13 (sección 19) |

La columna del iPad es una estimación: no he visto capturas de tu iPad.

## 15 bis. Proporciones a 1920 × 1080 (28-12-2026)
Medidas en el vídeo del usuario, con Logic a pantalla completa en su propio monitor [78–80]. **Mandan sobre las anteriores de anchos y grosores.** Píxeles reales, desde el borde izquierdo de cada zona.

| Zona | Medida |
|---|---|
| **LCD** | 264 × 48, de 828 a 1092: **siempre en el centro de la ventana** (960), con cualquier panel abierto. Transporte y Count In van pegados a sus lados, a 18 |
| Fila del título y barra de control | 86 en total; las cápsulas, de 35, centradas a 50 |
| Volumen general | En el centro del hueco entre el metrónomo y el grupo derecho |
| Inspector | 180 de ancho; tiras de 90 |
| **Cabecera de pista** | **325** de ancho; número en los primeros 20, sin barra de color |
| Pista baja (33–41) | Icono de 28 centrado en 46; `M S` en 71, `R I` en 118, nombre en 168, volumen de 40 en 273 |
| Pista media (130) | Nombre en 70 y botones debajo; volumen de 116 en 165; pan de 26 centrado en 301 |
| Pista alta (188) | Nombre y botones arriba, icono grande centrado debajo |
| Menús de la barra de pistas, listas y nombres | 13 px |
| Líneas entre paneles y bajo la barra de control | 2 px, negro puro [81] |
| Regla muy alejada | Un número cada 64 compases, a 49 px; línea entera en cada uno y otra corta, solo en la mitad de abajo, a medio camino [82] |

**Grosor de la letra.** Comparando la tinta de las mismas palabras: Logic, 1,9 veces la de SF Pro Light; OpenLogic, 1,3 con Light. Le corresponde *Medium* (500) en lo normal y *Semibold* (600) en lo destacado. Corrige lo que decía `animaciones.md`.

**Repetir y alargar.** La mitad de arriba del borde derecho repite y la de abajo alarga, también en regiones de 33 px y en MIDI. `Repetitions` cuenta la original: una de 4 compases hasta el 9 dice `2`, sin `+` si acaba justa.

## 16. Fuentes

- Capturas aportadas para el proyecto
- [Notas oficiales de Logic Pro 13](https://support.apple.com/109503)
- [CDM: Logic Pro 13](https://cdm.link/logic-pro-13-touch-and-intelligence/)
- [Production Expert: Logic Pro 13](https://www.production-expert.com/production-expert-1/logic-pro-13-splits-drum-stems-into-kit-pieces-and-rebuilds-the-browser)
- [Synth Anatomy: Logic Pro 13](https://synthanatomy.com/2026/11/apple-logic-13-ai-powered-assistant-redesigned-sound-browser-and-more.html)

---

## 17. Piano Roll (Logic Pro 11.2)

Origen: `referencias/logic11/pianoroll-01` a `10`. Valen para distribución y comportamiento; los colores y la forma de los controles generales salen de Logic 13. Medidas a 1920 de ancho, tomadas a ojo sobre las capturas.

- **Pestañas centradas:** Piano Roll, Partitura, Smart Tempo.
- **Barra:** Edición, Funciones, Visualización · plegar · automatización · entrada y salida MIDI (verde) · Catch (azul) · Vincular (dorado) · herramientas · nota y posición bajo el cursor · Ajustar · zoom.
- **Inspector local** (unos 275 px): cuantización temporal con botón `Q`, fuerza, swing, cuantización por escala y velocidad.
- **Cabecera:** nombre del pasaje y su pista; con notas seleccionadas, "Una nota seleccionada" o el número de notas y **el acorde reconocido**.
- **Teclado** de unos 38 px; filas de 16 px (192 por octava). Las filas de teclas negras son más oscuras. Las teclas de las notas seleccionadas se ven azules.
- **Pasaje:** franja con su nombre bajo la regla. Fuera de él la rejilla se oscurece y su final lleva una línea del color de la pista.

### Notas
- El color depende de la velocidad: 92 es amarillo oliva y 25, azul.
- Las seleccionadas pasan a un tono muy claro del mismo color.
- **Línea interior:** su longitud indica la velocidad (con 92, cerca del 72 % de la nota, igual que 92/127).
- Con etiquetas activas, la línea se sustituye por `G3 | 92`.

### Arrastrar
- La nota original queda atenuada en su sitio y la fila de destino se ilumina.
- Una burbuja muestra posición, longitud, tono y semitonos de diferencia (`E3 +4`).
- Al copiar, el cursor añade un `+` verde.

### Menú Visualización
Vincular · Una pista, Pasajes seleccionados · Ocultar inspector local, Nombres de batería, Etiquetas de nota · Transporte del pasaje, Color de nota, Desplazar al reproducir · Regla secundaria, Pistas globales y su configuración.

### Transformar
Ventana aparte con preajustes (`Humanizar`), condiciones de selección, operaciones por columna y tres botones: seleccionar, operar o ambas cosas.

---

## 18. Mezclador completo (Logic Pro 13)

Origen: `22` a `28-mixer-*.webp` en `referencias/logic13/`. Observado a ojo. Completa la sección 9.

### Filas, de arriba abajo
Ajuste · Reducción de ganancia · EQ · Entrada · Efectos de audio · Envíos · Salida · Grupo · Automatización · Icono de pista · Panorama · dB (fader y pico) · Fader y medidor · `R I` · `M S` · flecha de pila · Nombre.

- Etiquetas a la izquierda, en gris y alineadas a la derecha. El panel se desplaza en vertical y deja ver primero la parte inferior.
- Canales de unos 53 px en una captura de 1384 (unos 73 a 1920).
- Todos los canales reservan la misma altura de efectos: la del canal con más plugins.
- **Entrada:** símbolo mono o estéreo y nombre (`In 7-8`, `DB`). Los buses se muestran por su nombre.
- **Envíos:** botón azul con el bus y perilla pequeña al lado, a derecha o a izquierda.
- **Salida estéreo:** muestra `Mastering` atenuado bajo sus efectos. El canal Master solo tiene automatización, icono y volumen.
- **Panorama:** centrado, sin número; desplazado, número y arco verde.
- **Ranura vacía bajo el cursor:** se aclara y muestra flechas de menú.
- **Canal seleccionado:** toda la columna se aclara y su nombre lleva una franja rayada debajo.
- **Pilas:** flecha bajo `S` en la principal; una línea clara bajo los nombres une sus canales.
- **Con un solo activo:** `S` dorado; en las demás pistas la `M` parpadea (en la captura se ve vacía). La barra de progreso del LCD y el cabezal pasan a dorado.

### Diálogo pequeño (Normalizar ganancia)
Fondo oscuro translúcido, esquinas redondeadas, título centrado, etiquetas a la derecha, menús con doble flecha, `Cancelar` gris y `Aplicar` azul. El campo activo lleva un aro azul.

### También se ve
- **Ayuda rápida** como primera sección del Inspector: nombre y explicación de lo que hay bajo el cursor.
- Cabecera compacta sin volumen, con un punto de nivel a la derecha.
- Pasajes con zoom alto: el nombre se mantiene visible y se repite.

---

## 19. Plugins, crear pista, vidrio y grabación (Logic Pro 13)

Origen: `29` a `41` en `referencias/logic13/`. Observado a ojo.

### Ventana de plugin (`40`, `41`)
- Marco oscuro y redondeado con borde claro. Arriba, botón rojo a la izquierda, **nombre del canal** centrado y un icono a la derecha.
- Primera fila: encendido redondo azul, menú de ajustes (`Manual`) y, si el plugin lo admite, `Side Chain`.
- Segunda fila: anterior y siguiente, `Comparar` azul, `Copiar | Pegar`, deshacer y rehacer; a la derecha, `Visualización: Editor` y vincular.
- Centro: interfaz del propio plugin, sin modificar. Pie: **nombre del plugin**.

### Crear pista (`37`)
- Cuatro tarjetas: MIDI, Patrón, Session Player y Audio; cada una con icono circular, color propio y variantes. La elegida lleva borde azul.
- `Detalles` plegable: entrada, salida, ascendente, cargar patch, abrir Explorador, monitorización y armar para grabar.
- Pie: ayuda, número de pistas, `Cancelar` y `Crear` azul.
- También se crea una pista **arrastrando desde el Explorador** al espacio vacío; ahí aparecen los destinos posibles (`34`).

### Vidrio de menús y diálogos (`33`, `37`)
- Se distinguen, muy desenfocados, los colores de lo que hay detrás. **Es más translúcido de lo que parecía en la captura 17.**
- Selección azul viva con esquinas redondeadas, casi de borde a borde. Marca a la izquierda y separadores que no llegan a los bordes.

### Grabando (`31`)
- Pasaje nuevo **rojo**, con `*` delante del nombre; cabezal rojo y botón `R` con fondo rojo.

### Piano Roll en Logic 13 (`30`)
- Confirma la sección 17, ahora con tema oscuro. La barra es la de Logic 13 y el ciclo se ve en su regla.
- Deslizadores con tramo azul y tirador blanco en cápsula. Opción nueva `Snap To Scale`.
- Color por velocidad, de menor a mayor: azul, turquesa, verde, amarillo, naranja y rojo.

### Mezclador: selección múltiple (`38`, `39`)
- Con varios canales seleccionados se aclaran todos. Al mover un fader, los demás **conservan la diferencia en dB** (0,0 → -9,5 y -2,5 → -12,0).
- Pico: verde; amarillo cerca de 0; al pasar de 0, fondo naranja en pistas y **rojo en la salida**.
- La EQ activa dibuja su curva. Los instrumentos van en verde en la fila Entrada.
- El canal Master lleva `M` y `D`.

### Otros
- La barra de pistas puede mostrar **tres herramientas** (`29`).
- El Explorador previsualiza el sonido abajo, con onda, tempo y duración (`34`).
- Inspector con valores distintos en la selección: muestra `*` (`38`).

---

## 20. Inicio de proyecto y menú de instrumentos (Logic Pro 13)

Origen: `42` a `44` en `referencias/logic13/`. Observado a ojo.

### Elegir proyecto (`42`)
- **Barra lateral:** Proyecto nuevo, Recientes, cuadrículas de Live Loops, demos, plantillas de proyecto y mis plantillas.
- **Tarjetas:** Inicio rápido, Proyecto vacío y Live Loops. La elegida lleva borde azul y el nombre sobre fondo azul.
- **Detalles**, plegable: cuadrícula musical, Flex Time al importar, tempo con `Tap Tempo`, tonalidad, compás, dispositivos de entrada y salida, frecuencia de muestreo, fotogramas, audio espacial y formato envolvente.
- **Pie:** abrir un proyecto existente, `Cancelar` y `Elegir` azul.

### Crear pista: elegir instrumento (`43`)
- El borde y la variante elegida toman **el color de su tarjeta**: verde en MIDI, azul en Audio.
- El menú de instrumentos empieza con un **campo de búsqueda**. Después: canal vacío, patch por defecto, categorías con submenú y, al final, los plugins de terceros agrupados por tipo (`AU Instruments`...). En nuestra versión, ese grupo sería VST.

### Canal e Inspector (`44`)
- Canal con nueve efectos: la lista crece hacia abajo y desplaza envíos y salida, **a la misma altura en los dos canales** del Inspector.
- El canal del Inspector puede mostrar el icono de pista y su nombre sobre el color de la pista.
- Transporte con botón de pausa y más modos opcionales, según la configuración de cada usuario.
- LCD con frecuencia de muestreo (`44,1`) y tamaño de búfer (`128`).
- En el Explorador, un punto azul marca el patch cargado.

---

## 21. Interacción, menús y bucles (Logic Pro 13)

Origen: `45` a `64` en `referencias/logic13/`. Observado a ojo.

### Menú contextual de la cabecera de pista (`64`)
Orden y atajos; en Windows se aplica la conversión de `mecanicas-logic.md`.

1. Reasignar pista ›
2. Nueva pista de audio `⌥⌘A` · de instrumento `⌥⌘S` · Session Player `⌥⌘P` · MIDI externo `⌥⌘X` · con ajustes duplicados `⌘D` · con ajustes y contenido `⌥⇧⌘D`
3. Renombrar `⇧↩` · Eliminar `⌘⌫` · Eliminar sin usar `⇧⌘⌫`
4. Crear pila `⇧⌘D` · Deshacer pila `⇧⌘U` · Convertir carpeta en suma
5. Ocultar seleccionada `⌃H` · Ocultar no seleccionadas · Mostrar todas `⌃⇧H` · Alternar vista de ocultas `H`
6. Asignar color · Asignar icono
7. Componentes de cabecera › · Configurar cabecera `⌥T` · Guardar, aplicar y restablecer configuración
8. Usar como patch por defecto · Guardar como patch

### Menú de efectos (`63`)
Buscador · Recientes · categorías · `Audio Units` y `Logic` al final. Hasta cuatro niveles; cada submenú se solapa un poco con el anterior y, si no cabe, sube. El camino abierto queda en gris y solo el elemento bajo el cursor va en azul. El vidrio deja ver los colores del canal.

### Herramientas (`52` a `57`)
- Dos menús: clic y `⌘`-clic, cada uno con su marca. La segunda se usa manteniendo `⌘`.
- El cursor lleva al lado el icono de la herramienta.
- **Ganancia:** oscurece el pasaje y muestra una línea amarilla con los dB en ambos extremos; al soltar, la onda cambia de altura.

### Mover un pasaje (`54`)
- El original queda atenuado y sin contenido; el que se mueve, semitransparente.
- Líneas guía verticales en el inicio y el final.
- Burbuja: `Position` y diferencia (`4 4 3 1`, `+3 3 2 0`), `Length` y `Track`.
- El espacio vacío muestra un texto: arrastra aquí para crear pistas.

### Mute implícito, corregido (`52`, `53`)
Con un solo activo, la `M` de las demás alterna entre **letra turquesa y botón vacío**; no se rellena el fondo. El título del pasaje seleccionado en la pista en solo pasa a dorado y el de los pasajes mudos mantiene el color de su pista.

### Bucles (`50`, `51`)
Las repeticiones forman parte del mismo rectángulo, con **muescas arriba y abajo** en cada unión y contenido más tenue que el original.

### Step Sequencer: velocidad (`58`, `59`)
- El valor aparece como número y como altura de relleno. Varios pasos seleccionados llevan borde claro y **cambian juntos**.
- Colores por tipo: bombo magenta, caja y palmas naranja, platos turquesa, toms verde, shaker violeta.
- El pasaje de patrón se dibuja como una cuadrícula completa.

### Pistas altas (`50` a `57`)
Con filas de unos 130-160 px, nombre y controles quedan arriba y el **icono crece** debajo. El audio estéreo muestra dos ondas.

### Otras ventanas
- **Filtros del Explorador** (`45`): panel flotante con etiquetas de color por categoría.
- **Teclado musical** (`46`): velocidad, modulación, tono, pads de acordes y teclas del ordenador.
- **Channel EQ** (`50`): ocho bandas, cada una con su color, y curva sobre fondo azul oscuro.
- **LCD** (`47`): muestra el acorde tocado (`E m`) en el campo de entrada MIDI.
- Los diálogos modales oscurecen toda la ventana (`61`).

---

## 22. Automatización, menús superiores y paneles (Logic Pro 13)

Origen: `65` a `84` en `referencias/logic13/`. Observado a ojo.

### Automatización sobre las pistas (`79`, `81` a `84`)
- Con `A`, el botón de automatización de la barra queda azul. El pasaje se oscurece, su onda queda muy tenue y encima va la línea.
- **Cabecera:** aparece el botón azul `Track` junto a `M S R I`. Debajo: triángulo para desplegar más carriles, modo (`Read`), parámetro (`Volume`, `High Cut F…`) y valor en el cabezal.
- `Read` lleva fondo verde cuando hay automatización escrita; sin ella, solo texto verde. Igual en el canal del Inspector.
- El color depende del parámetro: valor de volumen en amarillo; el filtro del Channel EQ en azul claro.
- Línea fina con puntos redondos, valor escrito en los extremos (`31.0 Hz`, `20000 Hz`) y zona inferior algo más clara. Sigue recta después del último punto.
- **Curva:** con la herramienta de curva se arrastra el tramo entre dos puntos. La línea pasa a blanco mientras se arrastra y sale una burbuja con `Position` y el parámetro con su valor.

### Menús de la barra superior (`65`, `79`)
Son de **vidrio gris claro con texto oscuro**, a diferencia de los contextuales y desplegables, que son oscuros. Dejan ver manchas de color de lo que tapan. Selección azul con texto blanco.

- **Archivo:** Nuevo · Nuevo desde plantilla `⌘N` · Abrir `⌘O` · Abrir reciente › | Cerrar `⌘W` · Cerrar proyecto `⌥⌘W` · Guardar `⌘S` · Guardar como `⇧⌘S` · Guardar una copia · Guardar como plantilla · Volver a › | Alternativas › · Gestión › · Ajustes del proyecto › | Configurar página · Imprimir `⌘P` | Película › | Importar › · Exportar › · Bounce › · Compartir ›
- **Mezcla:** Mostrar automatización `A` · Crear, Convertir y Eliminar automatización › | Mover automatización con los pasajes › · Acceso rápido `⌃⌥⌘A` · Autoseleccionar parámetro en Read · Ajustes de automatización | Ajustes de grupo `⌥⇧G` · Grupos activos `⇧G` · Crear grupo `⌃⌘G` · Etiquetas y Asignaciones de E/S · Medición pre-fader | Buscar y añadir plugin `⌃⌘P` · Mastering Assistant | Dolby Atmos

### Barra de herramientas (`71`)
Franja de unos 55 px entre la barra de control y el resto; empuja todo hacia abajo. Icono con nombre debajo; atenuado si no se puede usar. Contiene: Articulación, Zoom de pista, Repetir nota, Borrar punto, Dividir por cabezal, Dividir por localizadores, Unir, Bounce de pasajes, Mover al cabezal, Valor de desplazamiento, Repetir, Cortar e Insertar sección, Insertar silencio, Fijar localizadores, Zoom, Colores.

### Personalizar la barra de control (`73`, `74`)
Panel flotante de vidrio con flecha hacia el LCD y cuatro columnas: Vistas, Transporte, Pantalla, Modos y funciones. Debajo: Aplicar por defecto, Guardar por defecto, Revertir. Formatos del LCD: Compases y proyecto (normal o grande), Compases y tiempo (normal o grande), Compases, Tiempo, Personalizado.

### Paneles de la derecha (`75` a `78`)
Unos 335 px de ancho, con pestañas centradas arriba. **Al abrirse, la zona de pistas se estrecha**.
- **Listas** `D`: Evento, Marcador, Tempo, Compás. Filtros por tipo y tabla con Posición, Nombre, Pista y Duración.
- **Bloc de notas:** Proyecto y Pista, con botón Editar.
- **Archivos:** Proyecto (audio usado, con miniatura de onda, frecuencia y bpm) y Todos los archivos.

### Ayuda rápida (`70`, `72`)
Título, descripción y atajo de lo que hay bajo el cursor. Va arriba del Inspector o en ventana flotante.

### Bounce (`66`)
Izquierda: destino (Sin comprimir, MP3, M4A, CD), inicio, fin, modo, incluir cola, información de tempo y normalizar. Derecha: tipo de archivo, bits, frecuencia, formato y dithering. Abajo, el espacio necesario y la duración.

### Editor de audio (`80`)
Pestañas Pista, Archivo y Smart Tempo. Solo se ve Pista con Flex Pitch (ver [flex.md](flex.md)). Falta ver la pestaña Archivo.
