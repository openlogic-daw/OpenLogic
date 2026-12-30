# Plan: Quick Sampler

30-12-2026. **Hechos los pasos 1, 3 y 4, y el 2 casi entero; OpenLogic sin compilar.** Detalle en `quick-sampler.md`. Primer instrumento propio; los efectos de audio los hace otra persona en paralelo.

**Meta:** la misma ventana, los mismos controles y el mismo comportamiento que en Logic 13. El sonido se ajusta midiendo contra Logic, porque su código es cerrado.

## Qué hay ya
- `logic_sampler.cc` convierte audio en un SoundFont que toca ACE Fluid Synth. Sin filtro, envolventes editables, LFO ni ventana.
- `flex_dsp` busca transitorios (para Slice) y la nota de un sonido (para Optimized).
- El importador de `.logicx` lee la muestra, la nota base, principio, final y volumen de cada Quick Sampler. Filtros y envolventes, sin mirar.
- La ventana común: marco, presets, Compare, deshacer. El Channel EQ sirve de modelo: motor LV2 y cara dibujada en OpenLogic.

## Decisiones
| Tema | Propuesta | Por qué |
|---|---|---|
| Formato | LV2 `a-quicksampler.lv2`, con la cara en `logic_quick_sampler.cc` | Igual que el Channel EQ: comparte presets, automatización y deshacer |
| Motor | Propio, y sus piezas (voces, envolventes, LFO, filtro, matriz) en archivos sueltos | Sampler y los sintetizadores usarán las mismas |
| Muestra | Una copia dentro del proyecto | Como hace OpenLogic hoy; el proyecto se puede mover |
| Proyectos ya hechos con Fluid Synth | Se quedan como están | No cambiar cómo suena algo ya guardado |

## Trabajos en los que apoyarse
| Pieza | Fuente | Uso |
|---|---|---|
| Voces y lectura de muestras | sfizz (BSD de 2 cláusulas, según terceros) | Estudiar y, si conviene, tomar partes |
| Filtros | *The Art of VA Filter Design*, de Zavalishin; sst-filters de Surge (GPL-3.0) | El libro, para escribir los nuestros; sst-filters, para comparar o usar |
| Flex (altura sin cambiar la duración) | Signalsmith Stretch (MIT) o Rubber Band (GPL) | Elegir oyendo y midiendo |
| Parámetros del `.exs` | ConvertWithMoss y exstools | Punto de partida; lo demás, con archivos de control |
| Comportamiento | Guía de Logic Pro de Apple | Qué hace cada control, con nuestras palabras |

Antes de copiar código se lee la licencia en su repositorio. Usar algo GPL-3.0 obliga a que lo distribuido con ello sea GPL-3.0; Ardour lo permite («versión 2 o posterior»).

## Pasos
1. **Estudiar en Logic.** Capturas de los cuatro modos (Classic, One Shot, Slice, Recorder), cada sección, menú y estado; recorrido, valor de fábrica y unidades de cada control. En un proyecto vacío nuestro, sin tocar los del usuario. Sale `docs/quick-sampler.md`.
2. **Medir el sonido.** Muestras de prueba (seno, ruido, clic) exportadas desde Logic: curva de las envolventes, pendiente y resonancia de cada filtro, ondas del LFO, respuesta a la fuerza, cambio de altura. En el mismo documento, con el algoritmo elegido para cada pieza.
3. **Motor básico.** Classic y One Shot: principio, final, bucle, fundidos, altura, filtro, amplitud, envolventes, LFO, matriz y polifonía. Con un programa de prueba que lo ejecuta fuera de OpenLogic.
4. **La ventana.** Onda con marcadores que se arrastran, secciones, menús y soltar un audio encima. Comparada con las capturas.
5. **Primera compilación y prueba.** Necesita el visto bueno del usuario.
6. **Slice.** Cortes por transitorios, por compás y en partes iguales; tecla inicial, Gate y Play to End.
7. **Flex y Follow Tempo.**
8. **Recorder.**
9. **Que lo use el resto de OpenLogic.** Arrastrar un audio a las cabeceras crea este Quick Sampler. Leer y escribir filtros, envolventes y LFO en los `.logicx`.
10. **Prueba final.** El mismo audio y las mismas notas en los dos programas, comparando el sonido y la ventana; y los 23 Quick Sampler del proyecto real.

Tras el paso 5 ya se puede usar para bajos, 808 y baterías.

## Lo que puede salir mal
- **Los filtros de Logic** tienen varios modelos con saturación propia: se parecerán, no serán idénticos. Se hace primero el de fábrica.
- **Flex** es lo más difícil de igualar; por eso va aparte.
- **El Mac es un emulador:** sirve para aspecto y audio exportado, no para tiempos ni animaciones.
- **Los iconos y muestras de Apple no se copian** al repositorio; los iconos se dibujan.
