# Mecánicas de Logic Pro para nuestra versión de Ardour

Investigación del 23-12-2026, actualizada con Logic Pro 13.0.1. Uso personal. Aspecto visual: [visual-logic13.md](visual-logic13.md). Base: Ardour 9.11 (diciembre de 2026).

**Fuera de alcance:** bibliotecas de samples, loops y sonidos. Flex Pitch ya entra: [flex.md](flex.md).
**Obligatorio:** conservar el soporte VST2/VST3 de Ardour.

Cómo leer el origen de cada dato:

- **[A]** documentación de Apple
- **[P]** lista de atajos de Production Expert (coincide con Apple en los atajos comparados)
- **[U]** consejo de usuarios o prensa especializada
- **[C]** conocimiento general, sin fuente leída: confirmar antes de programarlo

---

## 1. Las ideas que definen a Logic

1. **Una ventana y paneles de una tecla.** El mezclador, los editores y los controles aparecen y desaparecen sin perder de vista las pistas. [A][U]
2. **Casi no se cambia de herramienta.** Hay una herramienta para el clic normal y otra al mantener `⌘`. La combinación más recomendada es Puntero + Marquee. [A][U]
3. **La zona donde haces clic decide la acción.** Esquinas superiores: fundido. Mitad inferior: Marquee. Bordes: recortar. [A]
4. **Marquee corta sin cortar.** Seleccionas un trozo de varias regiones y al hacer clic, mover, silenciar o borrar, se divide solo. [U]
5. **Las tomas se componen arrastrando.** [A]
6. **Las pistas se pliegan en pilas.** Una pila se maneja como una sola pista. [A]
7. **Los plugins se ocultan con `V`.** Un usuario de KVR lo destaca como una de sus funciones favoritas. [U]

Quejas habituales, que podemos mejorar: demasiados atajos para memorizar, funciones ocultas y falta de Marquee en el Piano Roll. [U]

---

## 2. Aviso: los atajos de Logic cambiaron

Muchos tutoriales usan atajos antiguos. En la guía vigente:

| Tecla | Tutoriales antiguos | Logic actual [A][P] |
|---|---|---|
| `B` | Smart Controls [C] | Browser |
| `Y` | Library | Smart Controls |
| `O` | Loop Browser [C] | Project Files |

Apple lo confirma en las notas de Logic 13: `B` abre el Browser e `Y` pasa a Smart Controls. También cambian `⌘F` (buscar en el Browser) y `F` (mostrar Flex).

**Decisión:** seguimos la versión actual. Además se descartó la lista de Unison, porque no coincide con las otras dos (por ejemplo, da `⌥⌘S` para Smart Controls, que hoy crea una pista de instrumento).

---

## 3. Teclas modificadoras en Windows

| Mac | Windows | Nombre en Ardour | Nota |
|---|---|---|---|
| `⌘` | `Ctrl` | PRIMARY | Directo |
| `⌥` | `Alt` | SECONDARY | `Alt`+letra puede chocar con los menús |
| `⇧` | `Shift` | TERTIARY | Directo |
| `⌃` | sin equivalente cómodo | LEVEL4 | La tecla Windows la captura el sistema |

**Propuesta para `⌃`:** `⌃X` pasa a `Ctrl+Alt+X` cuando esté libre. Los choques se resuelven uno a uno.
Correspondencia comprobada en `libs/gtkmm2ext/keyboard.cc`. En Mac, Ardour asigna `⌃` y `⌥` de otra forma, pero no nos afecta.

---

## 4. Atajos prioritarios

"Acción de Ardour" es el nombre que ya existe en `gtk2_ardour/ardour.keys.in`. "Nueva" significa que no la encontré allí ni en los menús.

### Transporte

| Logic | Función | Acción de Ardour |
|---|---|---|
| `Espacio` | Reproducir o detener | `Transport/ToggleRoll` |
| `R` | Grabar | `Transport/Record` o `record-roll` |
| `⇧R` | Capturar lo que acabas de tocar | Nueva |
| `C` | Ciclo | `Transport/Loop` (también inicia la reproducción: revisar) |
| `K` | Metrónomo | `Transport/ToggleClick` |
| `⇧K` | Cuenta previa | `Transport/RecordCountIn` (graba con cuenta, no es un interruptor) |
| `Retorno` | Ir al inicio | `Transport/GotoStart` |
| `,` `.` | Retroceder, avanzar | `Common/playhead-backward-to-grid`, `playhead-forward-to-grid` |
| `U` | Ciclo sobre la selección, redondeado | `Editor/set-loop-from-edit-range` o `set-loop-from-region`, más redondeo |
| `⌥'` | Crear marcador | `Common/add-location-from-playhead` |

### Paneles

| Logic | Función | Acción de Ardour |
|---|---|---|
| `X` | Mezclador | `Common/show-mixer` cambia de página; hace falta panel inferior |
| `E` | Editor | Panel inferior existente, por adaptar |
| `P` | Piano Roll | Panel inferior existente, por adaptar |
| `W` | Editor de audio | Nueva como panel |
| `Y` | Smart Controls | Nueva |
| `B` | Browser | Nueva como panel único |
| `I` | Inspector (atajo de una guía de formación; no aparece en la lista [P]) | `Editor/show-editor-mixer` + `show-editor-props` |
| `A` | Automatización | Parcial: `show-touched-automation` |
| `G` | Pistas globales | Reglas existentes, por agrupar |
| `V` | Ocultar o mostrar todos los plugins | Nueva |
| `L` | Alternar Live Loops y pistas | `Common/show-trigger` |
| `1`-`9` | Screensets | `Editor/goto-visual-state-1` a `12` |

### Edición

| Logic | Función | Acción de Ardour |
|---|---|---|
| `T` + letra | Menú de herramientas junto al cursor | Nueva |
| `⌘T` | Dividir en el cursor de reproducción | `Editor/split-region` |
| `⌥⌘T` | Dividir por ciclo o Marquee | `separate-from-loop`, parcial |
| `J`, `⌘J` | Unir regiones (por pista, o regiones y notas) | `combine-regions` o `editor-consolidate`: comprobar cuál se comporta igual |
| `⌘R` | Repetir | `Editor/duplicate` |
| `Q` | Cuantizar | `Region/quantize-region`, `Notes/quantize-selected-notes` |
| `Z` | Ajustar zoom a selección o a todo | `Editor/zoom-to-selection` + `toggle-zoom` |
| `;` | Mover región al cursor de reproducción | `Region/align-regions-start`, por comprobar |
| `←` `→` | Región anterior o siguiente; mueve Marquee por transitorios | `tab-to-transient-*`, parcial |
| `⌥←` `⌥→` | Desplazar un paso | `Editor/nudge-backward`, `nudge-forward` |
| `M` `S` `⌃R` | Mute, solo, armar | `Editor/track-*-toggle` |
| `⌃B` | Bounce de la región | `bounce-regions-processed` |
| `⌘D` | Duplicar pista con sus ajustes | `duplicate-routes` |
| `H`, `⌃H` | Ocultar pistas | Nueva como atajo |

### Herramientas, después de `T`

`T` Puntero · `P` Lápiz · `E` Borrador · `I` Tijeras · `R` Marquee · `M` Mute · `S` Solo · `A` Fundido · `G` Ganancia · `J` Unir · `B` Pincel · `V` Velocidad · `Q` Cuantizar · `Y` Zoom · `X` Flex · `⇧T` Texto · `U` Selección de automatización · `W` Curva de automatización

Slip y Rotate también están en el menú, sin tecla asignada (captura 17).

---

## 5. Mecánicas principales

### 5.1 Ventana única
- **Logic:** barra de control arriba con transporte y botones de paneles; pistas al centro; Inspector a la izquierda; editores abajo; navegadores a la derecha. [A][U]
- **Ardour 9:** ya puede mostrar u ocultar los paneles izquierdo, derecho e inferior desde la barra.
- **Falta:** mezclador en el panel inferior, pantalla LCD central e Inspector con dos canales (pista y salida).

### 5.2 Marquee
- **Se acepta cuando:** se activa con `Ctrl` o desde la mitad inferior de una región; abarca varias pistas; un clic dentro divide en los límites; mover, silenciar, copiar y borrar actúan solo sobre ese trozo; reproducir empieza en la selección.
- **Base en Ardour:** Smart Mode (`set-mouse-mode-object-range`), que combina objeto y rango. Es el mejor punto de partida.

### 5.3 Quick Swipe Comping
- **Logic:** grabar varias pasadas crea una carpeta de tomas. Arrastrar sobre una toma la activa ahí y desactiva las demás. Al mover un límite se ajusta la toma vecina, sin dejar silencios. `⌥Q` alterna entre componer y cortar. Las composiciones se guardan aparte. [A]
- **Base en Ardour:** playlists por pista y capas de regiones.
- **Se acepta cuando:** se compone una toma final solo arrastrando, con fundidos automáticos en las uniones, y se puede deshacer y duplicar.

### 5.4 Track Stacks
- **Carpeta:** controla mute, solo y volumen sin cambiar el ruteo, como un VCA. [A]
- **Suma:** envía las pistas a un bus con sus propios efectos y envíos. [A]
- **Base en Ardour:** VCA para la carpeta; grupo + bus para la suma.
- **Falta:** plegado, resumen de regiones al cerrar y creación en un paso (`⇧⌘D`). Las carpetas pueden contener pilas de suma.

### 5.5 Modos de arrastre

| Logic [A] | Equivalente en Ardour |
|---|---|
| Overlap | Capas de regiones |
| No Overlap | Escrito (`ardour-cambios.md`); el código cubre los cuatro casos, falta probarlo (`videos-logic11.md`, apartado 4) |
| X-Fade | Falta: fundido automático al solapar |
| Shuffle L/R | Ripple, parcial: falta el intercambio de posiciones |

### 5.6 Automatización
- Read, Touch y Latch existen en ambos programas; Write casi nunca se usa. [A]
- `A` la muestra sobre todas las pistas.
- **Falta:** convertir automatización entre región y pista (`⌃⌘↑`, `⌃⌘↓`) y crear puntos en los bordes de una región.

### 5.7 Piano Roll
- **Logic:** Lápiz con longitud al arrastrar; la nota nueva copia la última editada; Pincel que pinta patrones; cuantización por escala. [A]
- **Ardour ya tiene:** panel inferior, pincel de notas, notas fantasma, acordes, colores por velocidad y varios carriles de automatización.
- **Falta:** aspecto, herramientas de Logic, patrones de pincel y cuantización por escala. Añadimos Marquee, que los usuarios echan de menos en Logic.

### 5.8 Smart Controls
Panel de perillas asignables a parámetros de cualquier plugin de la pista, incluidos VST. No hay equivalente en Ardour: es nuevo.

### 5.9 Live Loops y Step Sequencer
- **Logic:** celdas por pista, agrupadas en escenas; suena una celda por pista; por pista eliges entre celda y región. [A] Las pistas son filas y las escenas, columnas (capturas 18 y 19).
- **Ardour:** la página Cues ya lanza y graba clips. Faltan la vista junto a las pistas y la orientación.
- **Step Sequencer:** nuevo. En Logic 13 permite seleccionar varios pasos y copiarlos. [A]

### 5.10 Zoom y navegación
`Alt`+rueda hace zoom vertical y `Shift+Alt`+rueda horizontal. [U] Ardour ya usa `Alt`+rueda para el vertical; solo hay que cambiar el horizontal, que hoy es `Ctrl`+rueda. `⇧Z` guarda una vista; `⌥Z` y `⌥⇧Z` navegan entre ellas. [P]

---

## 6. Prioridades

| Orden | Bloque | Valor | Esfuerzo |
|---|---|---|---|
| 1 | Compilar Ardour 9.11 sin cambios | Imprescindible | Medio |
| 2 | Tema, iconos propios y atajos con equivalente directo | Alto | Bajo |
| 3 | Ventana única: LCD, Inspector, mezclador inferior | Muy alto | Alto |
| 4 | Menú `T`, segunda herramienta y Marquee | Muy alto | Medio |
| 5 | Quick Swipe Comping | Muy alto | Alto |
| 6 | Track Stacks | Alto | Alto |
| 7 | Modos de arrastre y automatización | Medio | Medio |
| 8 | Piano Roll y tecla `V` | Alto | Medio |
| 9 | Smart Controls | Alto | Alto |
| 10 | Live Loops y Step Sequencer | Medio | Muy alto |

La tecla `V` puede adelantarse al bloque 4: es pequeña y muy valorada.

---

## 7. Sin verificar

- Equivalencias con Ardour: los nombres de las acciones existen en el código, pero no se ha probado su comportamiento en el programa.
- Medidas y colores: resueltos en gran parte con las capturas de Logic 13. Faltan las zonas listadas en [visual-logic13.md](visual-logic13.md).
- Smart Controls, Step Sequencer y Smart Tempo: poca documentación leída.
- Opiniones de usuarios: muestra pequeña, no una encuesta.

---

## 8. Fuentes

**Apple**
- [Atajos globales](https://support.apple.com/guide/logicpro/lgcp02bf31b6/mac)
- [Notas de Logic Pro 13](https://support.apple.com/109503)
- [Atajos de pistas](https://support.apple.com/en-asia/guide/logicpro/lgcpb99be9c5/mac)
- [Comping](https://help.apple.com/logicpro/mac/10.4/en.lproj/lgcp317d758e.html) y [crear composiciones](https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcpb193382e.html)
- [Track Stacks](https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcp9bc4b63d.html)
- [Modos de arrastre](https://help.apple.com/logicpro/mac/10.4/en.lproj/lgcpf7c0a2ec.html)
- [Herramientas y zonas de clic](https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcp5b365bf4.html)
- [Notas en el Piano Roll](https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcpa904cb3a.html)
- [Modos de automatización](https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcpb1a6ab26.html)
- [Live Loops](https://support.apple.com/en-al/102113)

**Prensa y usuarios**
- [Production Expert: 817 atajos](https://www.production-expert.com/logic-pro-keyboard-shortcuts)
- [Sound On Sound: Marquee](https://www.soundonsound.com/techniques/marquee-tool-tips-logic), [atajos](https://www.soundonsound.com/techniques/logic-pro-key-commands) y [navegación](https://www.soundonsound.com/techniques/logic-pro-customisation-project-navigation)
- [MusicRadar: 13 mejoras de flujo](https://www.musicradar.com/tuition/tech/13-ways-to-improve-your-logic-pro-x-workflow-601389)
- [KVR: consejos favoritos](https://www.kvraudio.com/forum/viewtopic.php?p=9252725)
- [Capterra: opiniones](https://www.capterra.com/p/214597/Logic-Pro/reviews/?page=2)

**Ardour**
- [9.0](https://ardour.org/news/9.0.html), [9.5](https://ardour.org/news/9.5.html), [última versión](https://ardour.org/whatsnew.html)
- [Atajos por defecto](https://github.com/Ardour/ardour/blob/master/gtk2_ardour/ardour.keys.in)
