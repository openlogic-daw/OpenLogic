# Fallos conocidos

Encontrados el 25-12-2026 probando la última compilación (18:50). **Ninguno de esta lista está corregido.**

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
6. El nombre OpenLogic de la barra no abre ningún menú: faltan Settings y Key Commands. Alt K y Ctrl , tampoco abren nada.
7. Menú contextual de una zona vacía de pista: es el de Ardour (Play, Select, Nudge).
8. Menú de Audio FX: es el de Ardour (Favorites, By Popularity, By Creator).
9. Diálogos de Ardour con ventana de Windows: salir, recuperar tras un cierre y teclado virtual, que además tapa las pistas.
10. Smart Controls dice "Insert a plug-in to control it here" aunque hay instrumento y EQ.
11. Regiones grabadas con nombres como "Take6_Inst 1-4.1".
12. Otras teclas sueltas heredadas de Ardour que hacen cosas ocultas (leído en `ardour.keys.in`, sin probar): 0 y 9 cambian el tempo, 1 el modo de edición, 2 el punto de edición, 8 el punch, J recorta.

## Sin probar
Botón Level Overview (apagar y encender), rebote en Browser y loops, brillo al pulsar, soltar archivos desde el Explorador real (se probó con un programa propio que usa el mismo mecanismo de Windows) y plug-ins VST en esta compilación.
