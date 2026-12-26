# Fallos conocidos

Encontrados el 25-12-2026 probando la última compilación (18:50). **Todos tienen ya una corrección escrita, sin compilar ni probar.** No darlos por cerrados hasta verlos funcionar.

| Fallo | Qué se ha escrito |
|---|---|
| 1, 6, 7, 8, 10, 11, 12 | La causa se ve en el código y está cambiada |
| 2, 3 | Causa deducida leyendo, sin confirmar |
| 4 | Se guarda una copia de recuperación en cuanto se forman las tomas. No se ha reproducido el fallo |
| 5 | El Piano Roll pasa a lo recién grabado y la lista Event omite lo tapado |
| 9 | Salir y recuperar usan el aviso de macOS. El teclado virtual se llama Musical Typing, sin marco de Windows, y se abre abajo |

## Graves
1. **La tecla Y estropea el ratón.** En Logic abre la Library; aquí activa el modo Grid de Ardour (`ardour.keys.in:215`, `set-mouse-mode-grid`). Desde ahí:
   - las regiones no responden a los clics;
   - arrastrar en las pistas cambia el tempo (pasó de 120 a 72);
   - la barra sigue mostrando Pointer Tool, y elegirlo no lo arregla;
   - el modo sigue en un proyecto nuevo y al reabrir, y Deshacer puede traerlo de vuelta.
   - Salida: elegir Pencil Tool y después Pointer Tool.

## Medianos
2. **Punto de automatización:** en vertical recta no se mueve; en diagonal, sí. Causa sin averiguar.
3. **Tramo entre dos puntos:** arrastrarlo dibuja una selección en vez de mover la línea.
4. **Tomas tras un cierre inesperado:** al recuperar el proyecto no reaparece la carpeta de tomas, y la región no dibuja su nota en Tracks, aunque el Piano Roll sí la muestra. Guardando y abriendo con normalidad las tomas se conservan. Visto una vez.
5. **Grabar encima:** el Piano Roll se queda en el resto de la región antigua y no pasa a lo recién grabado. La lista Event muestra regiones tapadas por otras.

## Menores
6. Faltan Settings y Key Commands en los menús (el nombre OpenLogic ya no está en la barra). Alt K y Ctrl , tampoco abren nada.
7. Menú contextual de una zona vacía de pista: es el de Ardour (Play, Select, Nudge).
8. Menú de Audio FX: era el de Ardour. Cambiado por el de familias de Logic, sin compilar ni probar.
9. Diálogos de Ardour con ventana de Windows: salir, recuperar tras un cierre y teclado virtual, que además tapa las pistas.
10. Smart Controls dice "Insert a plug-in to control it here" aunque hay instrumento y EQ.
11. Regiones grabadas con nombres como "Take6_Inst 1-4.1".
12. Otras teclas sueltas heredadas de Ardour que hacen cosas ocultas (leído en `ardour.keys.in`, sin probar): 0 y 9 cambian el tempo, 1 el modo de edición, 2 el punto de edición, 8 el punch, J recorta.

## Encontrados leyendo el código (26-12-2026)
Corregidos sin compilar ni probar.
- **Efectos después del fader:** un efecto insertado desde un canal iba al final de la cadena, detrás del fader. Ahora entra antes del fader y de los envíos `Pre Fader` (`logic_strip_edit.cc`, `plugin_menu`).
- **`Move Up` / `Move Down`:** pasaban al motor también los procesadores ocultos (medidor, salida), que `Route::apply_processor_order` no admite. Ahora solo van los visibles.
- **Cambiar un envío de bus** perdía su nivel.
- **Doble clic en un fader o en un envío:** dejaba el control tocado, y en modo Touch seguía escribiendo automatización.

## Sin probar
Botón Level Overview (apagar y encender), rebote en Browser y loops, brillo al pulsar, soltar archivos desde el Explorador real (se probó con un programa propio que usa el mismo mecanismo de Windows) y plug-ins VST en esta compilación.
