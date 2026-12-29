# ARA (Melodyne y parecidos)

Escrito y compilado el 28-12-2026. **Probado con el plug-in de prueba de Celemony** (`ARATestPlugIn.vst3`, compilado aquí e instalado en `Common Files\VST3`), que lee las regiones y las devuelve tal cual. **Sin probar con Melodyne.** Magma StressBox, de Waves, tiene la interfaz pero no da nada (`getFactory ()` nulo); el escáner ya no lo cuenta. Visto: la entrada `(ARA)` del menú y el aviso cuando no se puede abrir.

ARA deja que un plug-in lea las regiones de la pista por sí mismo, sin *Transfer*. Solo VST3 y ARA 2.0 o posterior.

## Dónde está
| Archivo | Qué hace |
|---|---|
| `libs/ara/` | SDK de Celemony, versión 2.3.0, sin cambios. Apache 2.0 |
| `libs/ardour/ara_host.cc`, `ardour/ara_host.h` | Todo lo de ARA: el modelo, la lectura de audio, el tempo, guardar y recuperar |
| `libs/ardour/vst3_plugin.cc` | `enable_ara ()`, `pause ()` y el paso por `connect_and_run ()` |
| `libs/ardour/vst3_scan.cc` | Apunta qué plug-ins tienen ARA |
| `gtk2_ardour/plugin_selector.cc` | Segunda entrada del menú, `Nombre (ARA)` |
| `gtk2_ardour/processor_box.cc` | Lo pone el primero de los efectos y solo en pistas de audio |
| `gtk2_ardour/editor_selection.cc` | Las regiones elegidas se eligen también en la ventana del plug-in |

## Cómo funciona
- Diez veces por segundo, en el hilo de la interfaz, se compara el proyecto con lo que sabe el plug-in y se le dice lo que cambió: regiones, nombre y color de la pista, tempo y compás.
- Las regiones de una pista que usan los mismos archivos comparten la edición. Así, al cortar una región las dos mitades siguen editadas.
- Donde una región tapa a otra, solo se le da la de arriba.
- La ganancia, los fundidos y la envolvente de cada región se aplican después del plug-in.
- Con la entrada monitorizada, el plug-in se salta para que se oiga la entrada.
- Lo editado se guarda dentro del estado del plug-in, en el proyecto. Al duplicar la pista se copia.

## Lo que hay que saber
- La versión de la caché de VST3 pasa de 3 a 4: **el primer arranque vuelve a escanear todos los VST3**, una sola vez.
- Al añadir o quitar regiones, el plug-in se para un instante y la pista calla.

## Lo que falta
- **Fundidos cruzados** entre dos regiones: la de arriba corta a la de abajo.
- **Flex** y los efectos de región no se aplican: el plug-in lee el archivo original.
- La edición de una región borrada se pierde al guardar y cerrar.
- Undo de OpenLogic no deshace lo editado dentro del plug-in; para eso está el suyo.
- La tonalidad y los acordes del proyecto no se le dan.

## Qué se ha probado
Exportando la pista con el plug-in y sin él, en copias de *Prueba VST*, y comparando los dos WAV:
- Tal cual, mover, copiar, cortar, acortar, ganancia, silenciar, borrar y deshacer: iguales, salvo los fundidos automáticos de 64 muestras (diferencia máxima 0,002; con una región cortada, 0,005).
- Una región encima de otra: 0,011 en el borde.
- Guardar y reabrir, y duplicar la pista: idénticos.
- Reproducir, quitar el plug-in y salir del programa con él puesto: sin cierres ni avisos del plug-in.

Corregido por el camino: cierre al añadirlo (lista de regiones ya liberada), edición que no se guardaba fuera del hilo de la interfaz y cierre al destruirlo desde otro hilo (`ARAPlugin::bury`).

Sin mirar: la ventana del plug-in con las regiones elegidas (el de prueba no tiene ventana), cambios de tempo, ciclo y grabar con la entrada monitorizada.

## Qué probar con Melodyne
1. Que salga `(ARA)` en el menú tras el escaneo y que se abra con las regiones a la vista.
2. Reproducir, parar, ciclo y Bounce.
3. Mover, cortar, repetir, silenciar y borrar regiones; cambiar el tempo.
4. Guardar, cerrar y abrir. Duplicar la pista. Quitar el plug-in.
5. Grabar en esa pista con la entrada monitorizada.
