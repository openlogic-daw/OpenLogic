# Animaciones de OpenLogic

Manda lo **medido** en los vídeos del 24-12-2026 (`video-logic13.md`). Lo que no se ve en ellos sigue a criterio propio y va marcado.

## Decisión vigente (25-12-2026)

El usuario probó los rebotes del iPad y los vio excesivos. **Manda Logic de Mac**, con lo medido en `video-workflow-seids.md`, apartado 4. Los tiempos de `logic-ipad.md` quedan solo como consulta.

Compilado, **sin comparar con los tiempos medidos**: todo lo de la tabla marcado con (D).

**Corregido el 26-12-2026** con `videos-logic11.md`: `M`, `R`, medidores, avisos y plug-ins. Compilado; falta compararlo con lo medido. En la cabecera de pista el medidor baja a la misma velocidad, pero no lleva marca de pico.

## Reglas

1. **Logic casi no anima.** Lo que cambia la distribución de la ventana lo hace en un fotograma, sin deslizarse.
2. Solo se funde lo que flota: los menús al cerrar. Lo único que crece es un aviso. Nada se desliza.
3. Lo que sigue al cursor responde al instante.

## Tiempos en la aplicación

| Elemento | Qué hace | ms | Origen |
|---|---|---|---|
| Browser, editor, Mixer, pestañas, automatización, pistas nuevas | De golpe | 0 | medido |
| Menú, abrir | Entero y opaco, sin escala | 0 | medido |
| Menú, cerrar sin elegir | Se funde | 150 | medido |
| Menú, elegir (D) | La fila se apaga, vuelve y todo se funde a la vez | 70 + 100 + 150 | medido |
| Marca de la fila (D) | Salta de una a otra, sin deslizarse ni brillo | 0 | medido |
| Aviso, abrir / cerrar (D) | Crece desde muy pequeño, se pasa un 13–16 % y se asienta / de golpe | 270–330 / 0 | medido |
| Final de una lista (D) | Editores y Live Loops: tope seco. Listas del Browser: cede 28 px como mucho | ~150 | criterio |
| Cabezal, LCD y metrónomo (D) | Se actualizan una vez por fotograma de la pantalla (144 en un monitor de 144 Hz); antes, 25 | – | criterio |
| `F` y zoom | Salto directo | 0 | medido |
| Arrastrar una región | La copia sigue a la rejilla; líneas y etiqueta, al instante. Original y copia, al 50 % | 0 | captura fija; movimiento a criterio |
| `M` por solo ajeno | Alterna letra turquesa y vacío, sin fundido. También si está callada por su pila | 745 + 745 | medido |
| `R` grabando | **Rojo fijo**, no parpadea | – | medido |
| Medidores | Suben al instante; caen 11,8 dB por segundo; la marca de pico aguanta 800 ms | – | medido |
| Ventanas de plug-in | Sin animación | 0 | medido |

La maqueta (`maqueta/`) conserva sus animaciones anteriores, inventadas antes de tener los vídeos. **No sirve como referencia de movimiento.**

## Vidrio y tipografía

**Vidrio** de los menús (`logic_glass.cc`), ajustado a los fotogramas del video D:

| Valor | Menú oscuro | Menú claro |
|---|---|---|
| Fondo que deja pasar | 30 % | 52 % |
| Se le suma | 22 | 129 |
| Saturación | 1,4 | 1,5 |

- Línea interior clara de 1 px. **Sin línea negra por fuera:** era el borde que Windows dibuja y que nosotros pedíamos en negro.
- El desenfoque se calcula a un cuarto de tamaño, para que el menú abra antes.
- La maqueta conserva sus valores anteriores; no sirve como referencia.

**Tipografía.** Se usa la SF Pro instalada en Windows; los archivos no se copian al proyecto (la licencia de Apple no cubre programas para Windows).

- SF Pro Text por debajo de 18 px y SF Pro Display desde 18 px.
- Grosores: **Medium (500) en general y Semibold (600) en lo destacado**, desde el 28-12-2026 (`new_layout`, en `logic_draw.cc`); las cifras grandes siguen finas. Antes era Light, por lo medido en la maqueta: Medido en la palabra «Functions»: 208 en Logic, 213 aquí con Light, 268 con Regular. En el port a Ardour hay que volver a medirlo, porque depende del motor de texto.
- Idioma: solo inglés por ahora, con los nombres de las capturas de Logic. Decimales con punto.
- Espaciado entre letras por tamaño: de +0,018 em a 8,5 px hasta −0,024 em a 17 px.
- Respaldo: Inter y después Segoe UI.
