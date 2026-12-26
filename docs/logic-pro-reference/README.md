# Referencia de Logic Pro 11.0 para OpenLogic

Recorrido por la interfaz real de Logic Pro 11.0.0 en español, en macOS 15, hecho en un proyecto de prueba. Los textos de menús y botones son los que muestra la app; los módulos conservan sus nombres en inglés. «✓» o «☑» indica el valor que tenía esta instalación, que no siempre es el de fábrica.

| Documento | Contenido |
|---|---|
| [01-menus.md](01-menus.md) | Barra de menús completa, con submenús y atajos |
| [02-ventana-principal.md](02-ventana-principal.md) | Barra de control, inspector, biblioteca, área Pistas |
| [03-menus-contextuales.md](03-menus-contextuales.md) | Menús del botón derecho |
| [04-mixer.md](04-mixer.md) | Mezclador, **envíos y buses paso a paso**, etiquetas E/S |
| [05-plugins-efectos.md](05-plugins-efectos.md) | Efectos de audio: parámetros, modos, medidores |
| [06-efectos-midi.md](06-efectos-midi.md) | Efectos MIDI |
| [07-instrumentos.md](07-instrumentos.md) | Sintetizadores, samplers, baterías, teclados clásicos |
| [08-editores-midi.md](08-editores-midi.md) | Editor de teclado, partitura, secuenciador de pasos, listas |
| [09-audio-flex-loops.md](09-audio-flex-loops.md) | Editores de audio, Flex Time y Pitch, Smart Tempo, Session Player, Live Loops |
| [10-automatizacion-ajustes-exportacion.md](10-automatizacion-ajustes-exportacion.md) | Automatización, ajustes de app y proyecto, bounce, Smart Controls, grupos, masterización, Dolby Atmos |
| [11-comandos-teclado.md](11-comandos-teclado.md) | Los 2.112 comandos de teclado, 787 con tecla o Touch Bar |
| [12-workflow-animaciones.md](12-workflow-animaciones.md) | Arrastres, grabación, tomas, pilas, solo, zoom |

## No verificado
**Animaciones**: se observaron los estados, no las duraciones ni las curvas de movimiento. Hace falta grabar la pantalla en vídeo y medir fotogramas.

**No abierto o no probado**
- Módulos de terceros instalados (excluidos a propósito)
- External Instrument y Klopfgeist; paneles por pieza de Drum Kit Designer; paneles extendidos (›) de algunos instrumentos; Quick Sampler en modos Slice y Recorder; vista Details de ChromaVerb
- Compressor: pestañas Side Chain y Graph. Menú Compensation Mode de Binaural Post-Processing, tamaños de MultiMeter y otros puntos marcados en 05 y 06
- Separación de stems: visto el diálogo, no ejecutada
- Grabación de audio con micrófono y compilación entre varias tomas grabadas en ciclo
- Curvar la automatización con ⌃⇧arrastrar; modos Touch, Latch y Write en funcionamiento
- Ajustes: Sampler ▸ Memoria virtual, Asignaciones de E/S ▸ Extensiones de bounce y Entrada
- Vídeo, superficies de control físicas, MIDI externo, grabación de CD, colaboración y compartir
- Exportación: leídos los diálogos, no se exportó ningún archivo

**Sonido**: se documentan controles y valores visibles, no los algoritmos internos ni la respuesta de audio.

**Comparación con OpenLogic**: hecha para el Mixer, los menús Edit, Navigate, Mix y Functions, el clic derecho en una región y las carpetas de tomas (sección «Envíos, buses y comandos de Logic 11» de `docs/ardour-cambios.md`). También para los efectos de audio (sección «Efectos de Logic»). El resto de esta referencia no se ha contrastado con el código.
