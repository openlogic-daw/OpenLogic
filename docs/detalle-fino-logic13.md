# Detalle fino de Logic Pro 13: vidrio, esquinas, bordes y sombras

Manda sobre `visual-logic13.md` si se contradicen. Los números entre corchetes son capturas de `referencias/logic13/`.

## 1. Escala y precisión

- La maqueta usa la escala de la captura 2. La serie `45`-`84` es más pequeña: cápsula de 28 px frente a 36. **Factor 1,28.**
- Las tablas dan «captura» (medido) y «maqueta» (× 1,28, redondeado).
- Son fotogramas de vídeo comprimidos. Error estimado: ±0,5 px en radios (algo más en los pequeños), ±3 niveles en grises. Los bordes de 1 px pueden salir con el tono alterado.
- **M** = medido. **V** = visto en ampliación, sin medir.

## 2. Vidrio de los menús (M)

Calculado con la misma escena con y sin menú: `resultado = t × saturar(desenfocar(fondo)) + tinte`. Comparación visual en `vidrio-real-y-calculado.png`; se repite con `herramientas/medir_fino.py`.

| | Oscuro, herramientas [81, 82] | Oscuro, efectos [62, 63] | Claro, barra superior [65, 66] |
|---|---|---|---|
| Desenfoque (sigma), captura | 10 px | 9 px (poco definido) | 7 px |
| Desenfoque, maqueta | 13 px | 11 px | 9 px |
| Parte del fondo que pasa (`t`) | 0,69 | 0,46 | 0,52 |
| Saturación | 1,4 | 1,6 | 1,5 |
| Luz sumada | 28 | 37 | 129 |
| Color sobre fondo `#1a1a1a` | `#2e2e2e` | `#313131` | `#8e8e8e` |

- Valores de partida: oscuro, 12 px, `t` 0,55, saturación 1,5, suma 33. Claro, 9 px, 0,52, 1,5, 129.
- El valor `t` de los oscuros es incierto (0,46-0,69): depende de cuánto color haya detrás.
- **Curvatura en el canto (V):** en [83] la franja dorada se dobla al llegar a los lados y en [79] aparece una línea azul en el borde izquierdo, a la altura de una mancha azul. Parece refracción, limitada a los últimos píxeles. Fuerza sin medir: se ajustará comparando.

### Estructura del menú
| Pieza | Captura | Maqueta |
|---|---|---|
| Radio, oscuro | 8,5 | 11 |
| Radio, claro | 9,4 | 12 |
| Radio de la selección | 4-5 | 6 |
| Hueco entre selección y borde | 3 | 4 |
| Fila: contextual / herramientas y barra superior | 16,5 / 18 | 21 / 23 |

- **Borde oscuro (M):** línea interior clara de 1 px, más luminosa arriba (`#545454`) que a los lados (`#313131`), y fuera 1 px casi negro (`#101010`).
- **Borde claro (M):** arriba `#bbb7b4`, lados y abajo `#a2a2a2`-`#a8a8a8`; fuera, 1 px casi negro.
- **Separador (M):** 1-2 px `#454545` sobre `#303030`; empieza donde el texto, no en el borde.
- **Selección (M):** `#2b64f9`. Texto blanco.
- **Sombra (M):** muy corta sobre fondo oscuro: baja de 20 a 17 y desaparece en unos 6 px.
- **Texto (V):** oscuro: blanco; atajos y desactivados, gris. Claro: casi negro; desactivados, gris medio.
- **Buscador (V):** cápsula hundida casi negra, con cursor azul.

## 3. Cápsulas de la barra de control (M) [68]

- Extremos totalmente redondos. Cuerpo `#393939` liso, sin degradado.
- Línea superior e inferior de 1 px `#555555`-`#5b5b5b`; los lados, más tenues (`#3e3e3e`). Fuera, 1 px `#0f0f0f`-`#141414`.
- **Encendido:** óvalo gris `#6f6f6f` con borde algo más claro, dentro de la cápsula. No es azul.
- **Metrónomo / claqueta encendido:** óvalo morado.
- **LCD:** hundido, no elevado: `#111316`, línea oscura arriba y clara abajo (`#252525`).
- **Volumen general:** ranura redonda `#0f0f0f` con reflejo de 1 px abajo (`#242424`).
- En la serie nueva el fondo es `#1f1f1f`; en la captura 2 las cápsulas son `#262a2b`, más azuladas. Uso los de la captura 2 para no mezclar.

## 4. Ventanas y diálogos

| Pieza | Radio captura | Radio maqueta |
|---|---|---|
| Diálogo (Bounce) [66] | 11-12 (M) | 15 |
| Botón Aceptar | 4 (M) | 5 |
| Ventana de plugin [50] | unos 8 (V) | 10 |
| Panel de vidrio grande [73] | unos 11 (V) | 14 |

- **Diálogo (M):** cuerpo `#1b1b1b`, cabecera `#212121`, línea superior `#333333`, exterior `#0c0c0c`. Sombra amplia: unos 27 px (35 en la maqueta).
- **Ventana de plugin (M):** la activa lleva **borde blanco de 1-1,5 px** (`#f9f9f9`), con 1 px oscuro a cada lado. Cuerpo `#1b1b1b`. Sin sombra apreciable.
- **Fondo al abrir un diálogo modal (M) [60, 61]:** no es un negro transparente: equivale a cubrir con `#171717` al 65 %. Lo claro baja mucho y lo oscuro casi nada.

## 5. Canal y botones

| Pieza | Radio captura | Radio maqueta |
|---|---|---|
| Ranura con contenido | 3-4 (M) | 4,5 |
| Botón Snap | 3,8 (M) | 5 |

- **Ranura gris (M):** `#2d2d2d`, línea superior `#323232`, inferior `#333333`, sobre `#1f1f1f`.
- **Ranura azul (M):** cerca de `#0d5295`, con borde superior algo distinto por el suavizado.
- **Ranura vacía (M):** hundida, `#1a1a1a`, con línea superior `#1c1c1c`; apenas se distingue.
- **Ranura elegida (V):** contorno blanco de 1 px.
- **M S y R I (V):** un solo botón por pareja, con línea vertical tenue en medio.
- **Mando de panorama (V):** disco gris con anillo negro y marca blanca corta arriba.
- **Fader (V):** tirador gris con estrías horizontales y línea blanca central más ancha que el tirador.
- **Grupo de filtros del mezclador (V):** botones azules pegados con líneas claras; solo se redondean los extremos.
- **Etiquetas del Explorador (V):** sin elegir, fondo casi negro y texto de color; elegida, relleno de ese color y texto claro.

## 6. Pasajes

- **Radio:** 3-4 px en la captura (M), 4,5 en la maqueta. Solo se ha podido medir bien la parte superior.
- **Separación:** 2 px casi negros entre pasajes de pistas vecinas (M).
- **Título elegido (M):** claro y casi plano (`#b9fecc` en verde); debajo, línea oscura de 1-2 px antes del cuerpo.
- **Título sin elegir (V):** mismo tono que el cuerpo, con línea clara fina arriba.
- **Unión de bucle (V):** muesca oscura en rombo entre repeticiones.
- **Foco de la zona activa (M):** 1 px `#697787` con 1 px oscuro alrededor.
- **Al arrastrar (M) [53, 54]:** original cerca del 50 % sobre el fondo; la copia, algo más oscura y con título gris azulado.

## 7. Automatización y burbujas

- **Línea (V):** unos 2 px, azul claro, con punto redondo; blanca al arrastrar. Debajo, relleno algo más claro.
- **Fuera del pasaje (V):** la línea sigue, más tenue.
- **Burbuja (M):** fondo `#141414`, igual que la zona de pistas; borde fino `#373a39`; radio de unos 3-4 px (V). Pico hacia el pasaje al moverlo.
- **Texto (V):** nombres en gris a la derecha; el valor que cambia, blanco; los demás, amarillo pálido.
- **Ganancia (V):** línea y valores en amarillo verdoso.

## 8. Pendiente

- Fuerza y ancho de la refracción en los bordes.
- Animaciones: apertura, parpadeo al elegir, transiciones. **No se ven en imágenes fijas**; haría falta vídeo. Mientras tanto, propuesta propia en `animaciones.md`.
- Aspecto al pasar el cursor en la mayoría de botones.
- Una captura sin comprimir (PNG directo de un Mac) reduciría el error de los bordes de 1 px.
