# Animaciones de OpenLogic

Manda lo **medido** en los vídeos del 24-12-2026 (`video-logic13.md`). Lo que no se ve en ellos sigue a criterio propio y va marcado.

## Cambio decidido el 25-12-2026 (hecho)

El usuario quiere **menús y rebotes como en el iPad**. Para ellos mandan los tiempos de `logic-ipad.md`, «Animaciones medidas», y no las reglas 1 y 2 ni las filas de menús de la tabla. Todo lo demás sigue igual. Hecho así: el menú abre con un rebote de unos 290 ms y cierra en 110 ms; el panel inferior se desliza en 250 ms.

## Reglas

1. **Logic casi no anima.** Lo que cambia la distribución de la ventana lo hace en un fotograma, sin deslizarse.
2. Solo se funde lo que flota: los menús al cerrar, los diálogos y su velo. Nada crece, rebota ni se desliza.
3. Lo que sigue al cursor responde al instante.

## Tiempos en la aplicación

| Elemento | Qué hace | ms | Origen |
|---|---|---|---|
| Browser, editor, Mixer, pestañas, automatización, pistas nuevas | De golpe | 0 | medido |
| Menú, abrir | Entero y opaco, sin escala | 0 | medido |
| Menú, cerrar o elegir | Se funde con el elemento aún iluminado, sin parpadeo | 150 | medido (130–170) |
| Diálogo y velo, abrir / cerrar | Fundido a la vez, sin escala | 170 / 230 | medido |
| `F` y zoom | Salto directo | 0 | medido |
| Arrastrar una región | La copia sigue a la rejilla; líneas y etiqueta, al instante | 0 | captura fija; movimiento a criterio |
| `M` por solo ajeno | Alterna letra turquesa y vacío, sin fundido | 1100 por ciclo | criterio |
| `R` grabando | Alterna dos rojos, sin fundido | 1000 por ciclo | criterio |
| Medidores | Suben al instante; caen un 10 % por fotograma | – | criterio |
| Ventanas de plug-in | Sin animación | 0 | criterio, por la regla general |

La maqueta (`maqueta/`) conserva sus animaciones anteriores, inventadas antes de tener los vídeos. **No sirve como referencia de movimiento.**

## Vidrio y tipografía

**Vidrio** (menús y avisos; código en `maqueta/menus.js`). Implementación propia de las fórmulas de `assios/liquid-glass.md`, con valores ajustados a capturas de Logic 13:

| Valor | Menú oscuro | Menú claro (barra superior) |
|---|---|---|
| Fondo que deja pasar | 40 % | 36 % |
| Tinte | gris 83, opacidad 0,60 | gris 206, opacidad 0,64 |
| Resultado sobre fondo casi negro (22–26) | gris 59–60 | gris 140 |
| Saturación | 1 (sin avivar) | 1 |
| Desenfoque | 10 px | 10 px |

- **Refracción:** ley de Snell con índice 1,5, zona curva de `H × 0,25` (4 a 20 px), desvío máximo de `min(H × 0,8, 60 px) × (0,4 + 0,07)`. El rojo se desvía un 10 % más y el azul un 10 % menos.
- **Encima:** ruido del 2,5 % y un hilo blanco tenue en el canto, algo más vivo arriba. Línea negra de 1 px por fuera.
- El tinte se dedujo del color final en las capturas (comprimidas), así que es aproximado. El desenfoque y la refracción están a ojo.
- «Nítido, como WacOS» conserva la versión intensa: saturación 1,8 y refracción 0,6.

**Tipografía.** Se usa la SF Pro instalada en Windows; los archivos no se copian al proyecto (la licencia de Apple no cubre programas para Windows).

- SF Pro Text por debajo de 18 px y SF Pro Display desde 18 px.
- Grosores: Light (300) en general y Regular (400) para lo destacado (`M S R I`, títulos). Logic usa Medium y Semibold, pero Windows pinta más grueso. Medido en la palabra «Functions»: 208 en Logic, 213 aquí con Light, 268 con Regular. En el port a Ardour hay que volver a medirlo, porque depende del motor de texto.
- Idioma: solo inglés por ahora, con los nombres de las capturas de Logic. Decimales con punto.
- Espaciado entre letras por tamaño: de +0,018 em a 8,5 px hasta −0,024 em a 17 px.
- Respaldo: Inter y después Segoe UI.
