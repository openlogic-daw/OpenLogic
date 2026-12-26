# Pantalla de carga de Logic Pro

Fuente **E**: youtube.com/watch?v=9IXIscxXiKQ (J Media Group, septiembre de 2024, 2:33), más una captura del usuario. Analizado el 25-12-2026.
Es **Logic Pro 11.0.1** en macOS Sequoia, modo claro. **Estado:** tarjeta oscura y ventanita de progreso escritas en `splash.cc`, **sin compilar ni probar**. El apartado 4 describe cómo era antes.

Fuente **F**: captura del usuario, Logic Pro **11.1** en **modo oscuro**, pantalla de 1920 × 1080 (`f-pantalla-de-carga-oscura.png`, recortada). Añadida el 25-12-2026.

Cómo leerlo:
- **Visto:** sale en el video. **Código:** leído en `ardour/`, sin abrir el programa. **Propuesta:** pendiente de decidir.
- Capturas: `referencias/logic13/video/e-SSSS-*.jpg`, donde `SSSS` son segundos. Los números amarillos son el tiempo del video.
- Medidas de los apartados 2 y 3 en píxeles del video E (1670 × 1080), con error de 1 o 2. No se conoce la escala real de esa pantalla: usar las **proporciones**.

## 1. Secuencia (visto)

Arranque completo, abriendo directamente un proyecto:

| Segundo | Qué se ve | Duración |
|---|---|---|
| 110,1 | Aparece la tarjeta de inicio | unos 2,5 s |
| 112,6 | La tarjeta ya no está | |
| 112,8 | Ventanita con barra de progreso | unos 3,3 s |
| 116,1 | Ventana principal, con el proyecto ya cargado | |

- La tarjeta aparece y desaparece **de golpe**: entre fotogramas separados unos 70 ms no se ve fundido ni cambio de tamaño.
- Las duraciones dependen del Mac, los plugins y el proyecto. No son tiempos que haya que imitar.
- En otro arranque (segundo 78) sale un aviso cuando la tarjeta ya se ha ido; no quedan superpuestos.

## 2. Tarjeta de inicio (`e-0038`, `e-0110`)

```
┌──────────────────────────────────────────────┐
│                         (logo de Apple)      │
│    ┌─────────┐                               │
│    │         │          Logic Pro            │
│    │  icono  │          Version 11.0.1       │
│    │         │                               │
│    └─────────┘          texto de estado      │
│                         copyright, 3 líneas  │
└──────────────────────────────────────────────┘
```

Sin barra de título, botones ni barra de progreso. Fondo liso `#e5e5e5`, esquinas poco redondeadas y sombra suave.

| Pieza | x | y | Detalle |
|---|---|---|---|
| Tarjeta | 0 a 506 | 0 a 283 | proporción 1,79 a 1 |
| Icono | 52 a 179 | 55 a 180 | unos 127 de lado, 25 % del ancho; algo por encima del centro |
| Logo de Apple | 233 a 262 | 31 a 65 | gris `#818183` |
| Nombre | desde 233 | 98 a 121 | negrita, casi negro; la pieza de más peso |
| Versión | desde 233 | 138 a 146 | pequeña, gris |
| Estado | desde 233 | 189 a 198 | pequeño, gris; una línea |
| Copyright | 233 a 482 | 212 a 247 | mismo tamaño, tres líneas |

Toda la columna de texto está alineada a la izquierda en x = 233, el 46 % del ancho.

### Modo oscuro (`f-pantalla-de-carga-oscura`)

**Es la referencia para OpenLogic.** La composición es la misma que en claro; cambian los colores. Medidas en píxeles de una pantalla de 1920 de ancho:

| Pieza | x | y | Color |
|---|---|---|---|
| Tarjeta | 0 a 541 | 0 a 301 | fondo liso `#262422`, gris algo cálido |
| Borde | 1 píxel | | claro `#575350`, con una línea casi negra por fuera |
| Icono | 55 a 192 | 54 a 190 | 137 de lado |
| Logo de Apple | 250 a 280 | 32 a 69 | gris `#8e8d92` |
| Nombre | desde 249 | 104 a 128 | casi blanco `#fefcfb`, negrita |
| Versión | desde 250 | 146 a 154 | gris claro, cerca de `#bdbbb9` |
| Estado | desde 250 | 203 a 213 | gris claro, cerca de `#cbc9c7` |
| Copyright | 249 a 516 | 228 a 268 | gris claro, cerca de `#d1cecf` |

- Los grises del texto son el píxel más claro de letras muy finas: aproximados.
- **Posición: no va en el centro de la pantalla.** Está centrada a lo ancho, pero **alta**. En la captura de 1919 × 1079:
  - izquierda en x = 689 y derecha en 1230: unos 689 libres a cada lado;
  - arriba en y = 192 y abajo en 493: 192 libres por encima y 586 por debajo, casi una parte por cada tres;
  - su centro cae en y = 342, el **32 %** del alto.
  - Para otras pantallas: `x = (ancho - ancho_tarjeta) / 2`, `y = (alto - alto_tarjeta) × 0,25`. Es una regla deducida de esta captura (daría 194; lo medido es 192).
- La barra de menús ya muestra los menús de Logic mientras carga.

### Textos de estado

Cambian en el mismo sitio, sin animación visible. Orden en el arranque completo:

1. `Initializing Loop Browser`
2. `Searching for Audio Unit plug-ins`
3. `Updating information about Audio Unit plug-ins`
4. `Scanning Sampler Instruments`

La captura F muestra otro, `Initializing Sequencer Engine`; no se sabe en qué puesto va.

La línea puede quedar vacía: ocurre justo antes del cierre inesperado (segundo 39,8). Puede haber otros textos demasiado breves para verlos en las muestras.

## 3. Ventanita de progreso (`e-0113`)

| Pieza | Medida | Detalle |
|---|---|---|
| Ventana | 402 × 101 | gris claro `#e8e8e8`, esquinas redondeadas, sombra |
| Título | centrado, franja de 26 de alto | `Logic Pro`, negrita pequeña; línea fina debajo; sin botones |
| Barra | de x = 20 a 382, en y = 61 | muy fina, carril `#d7d7d7`, relleno azul |
| Texto | debajo, a la izquierda | nombre entre comillas de lo que carga |

- Nombres vistos: `"Channel EQ"`, `"Compressor"`, `"Alchemy"`, `"Mastering Assistant"`. Al final la línea queda vacía.
- La barra apenas avanza: sigue casi al principio cuando se abre el proyecto.
- Interpretación: es la carga de los plugins del proyecto. No se ha visto un arranque sin proyecto, así que no se sabe si ahí también sale.

## 4. Qué tiene OpenLogic hoy (código)

- `ardour/gtk2_ardour/splash.cc` pinta `resources/OpenLogic-splash.png` (400 × 348, fondo oscuro, icono y nombre) en una ventana centrada y sin bordes.
- El texto de estado ya existe: `Splash::message` lo escribe en blanco y negrita, abajo a la izquierda (x = 10, a 30 del borde inferior).
- Los mensajes llegan por `ARDOUR::BootMessage`. Ya hay, entre otros: `Loading configuration`, `Discovering Plugins`, `Scanning VST3 Plugins`, `Indexing Plugins...`, `Connect to engine`, `Loaded track/bus %1`, `Session loading complete`.
- La ventana se cierra al hacerle clic y, en Windows, se oculta cuando sale un diálogo.
- `about.cc` usa **la misma imagen** en la ventana «Acerca de»: cambiarla afecta a las dos.

## 5. Propuesta para OpenLogic

1. **Tarjeta oscura**, con las medidas y colores de «Modo oscuro»: icono de OpenLogic a la izquierda; nombre, versión, estado y créditos a la derecha.
2. **Sin el logo ni el copyright de Apple.** En su lugar, los créditos y la licencia de OpenLogic y Ardour.
3. **Posición** alta, con la regla de «Modo oscuro». Hoy `splash.cc` la pone en el centro exacto con `WIN_POS_CENTER`: hay que quitarlo y calcular la posición con el monitor donde se abre.
4. **Estado** en gris pequeño y sin negrita, dentro de la columna. Hay que cambiar en `splash.cc` la posición, el color y la zona que se repinta (hoy, los 30 píxeles de abajo).
5. **Versión** escrita por el código, no dentro de la imagen, para no rehacerla en cada versión.
6. **Textos en inglés** al estilo de Logic, diciendo lo que OpenLogic hace de verdad: `Searching for VST3 plug-ins`, no `Audio Unit`.
7. **Ventanita de progreso** al cargar el proyecto. `Loaded track/bus %1` sirve de base para el texto; falta comprobar si se puede saber el total para la barra.
8. Imagen propia para «Acerca de», o comprobar que la nueva también queda bien ahí.

### Cómo quedó escrito
- Al abrir un proyecto, la tarjeta deja paso a la ventanita. La barra avanza con las pistas cargadas; el total sale de contarlas en el archivo del proyecto. Se ve el nombre de la pista, no el del plug-in.
- La ventanita en oscuro se hizo a criterio propio. Ya se conoce la real (`videos-logic11.md`, apartado 2): falta comparar los colores.
- Los créditos dicen que se basa en Ardour y es software libre, sin nada de Apple.
- La versión que muestra es la de Ardour (`VERSIONSTRING`).

## 6. Falta confirmar

- **Logic 12 y 13:** no se encontró ninguna imagen de su pantalla de carga. En un hilo de logicprohelp.com sobre la 12.0.1 un usuario habla del número de versión que ve al abrir, lo que apunta a que sigue existiendo. El diseño puede haber cambiado.
- **Ventanita de progreso en modo oscuro:** vista el 26-12-2026; colores y medidas en `videos-logic11.md`, apartado 2.
- **Arranque sin proyecto:** resuelto el 26-12-2026. No sale la ventanita: 2,45 s del clic al selector (`videos-logic11.md`).
- **Radio exacto** de las esquinas y tipografía en puntos reales.
