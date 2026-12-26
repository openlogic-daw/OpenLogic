# Flujo de trabajo y animaciones

Observado con capturas sucesivas, no con vídeo: se describe cada **estado** visible, pero **no se midieron duraciones ni curvas de aceleración**. Las animaciones se pueden apagar en Ajustes ▸ Visualización ▸ General ▸ Mostrar animaciones.

## Arrastrar pasajes
- **Mover**: el original se queda atenuado en su sitio y una copia semitransparente sigue al puntero, ajustada a la rejilla. Aparece una guía vertical blanca en toda el área y el LCD muestra la posición de destino (11 1) en lugar de la del cabezal
- **Loop** (esquina superior derecha): las repeticiones se dibujan mientras se arrastra, con el mismo color algo más oscuro y una muesca redondeada en cada unión, arriba y abajo. Es un solo objeto con una sola cabecera
- **Acortar** (borde inferior derecho): la parte recortada se ve en **gris** hasta soltar, con las notas aún visibles
- Guía vertical y etiqueta emergente aparecen también al mover puntos de automatización (Posición, Volumen)

## Grabar
1. R: el botón Grabar se pone rojo, Reproducir verde, y el LCD adquiere un **fondo rojizo**
2. **Compás de entrada**: el LCD cuenta desde el compás anterior (16 2…) mientras el cabezal, ya **rojo**, espera quieto en el punto de grabación. El botón R de la pista pasa a rojo sólido
3. Al empezar, crece un pasaje **rojo** detrás del cabezal, con las notas apareciendo en vivo y un asterisco en el nombre («*#default»)
4. Al detener, el pasaje toma el color de la pista, se redondea a compases completos y queda seleccionado
- Los medidores se mueven en el canal y dentro del deslizador de volumen de la cabecera

## Musical Typing (⌘K)
Ventana «Escritura musical – pista»: teclado completo en miniatura con la zona activa en azul; fila Inflexión (1–2, azul), Modulación (3–8, morado, «no» a «máx.»); sostenido con tabulador (verde); teclas A S D F G H J K L Ñ { y W E T Y U O P; Octava Z/X (dorado) y Velocidad C/V (naranja) con su valor (C2, 98). Dos botones cambian entre teclado visual y escritura musical.

## Ciclo y zoom
- **C**: la franja de ciclo pasa de gris a **dorada** en la regla y el botón de ciclo también se vuelve dorado
- **Z**: la selección ocupa toda la vista, en horizontal y vertical; el icono de la pista crece con la altura. Otra vez Z restaura el zoom previo

## Carpetas de tomas y compilación
Empaquetar: menú contextual ▸ Carpeta ▸ Empaquetar carpeta de tomas ⌃⌥⌘F. (⌃⌘F es pantalla completa de macOS.) Otras opciones: Empaquetar carpeta · Desempaquetar carpeta en pistas nuevas ⌃⇧⌘U / existentes ⌃⌘U.
- El pasaje resultante tiene en la cabecera **▶ (abrir) · número o letra (menú) · icono de compilación rápida**
- Al abrir, las tomas aparecen debajo, en carriles colgando de la pista con un corchete lateral, y las pistas inferiores bajan
- **Compilar**: deslizar el puntero sobre una toma elige ese tramo. Lo elegido queda en color; lo descartado, en gris. La carpeta pasa de «1» a **«A»** (nueva compilación), con uniones verticales claras y una etiqueta Posición / Duración durante el gesto
- Los pasajes seguidos sin solape quedan en la misma toma. En la prueba, dos pasajes solapados también quedaron en la toma 1, recortados; **no se verificó** la compilación entre varias tomas grabadas en ciclo
- Menú: toma activa ✓ — Crear nueva compilación · Renombrar toma ⇧T · Eliminar toma ⌥⇧⌫ · Compactar ⌥⇧U · Compactar y combinar ⌥U · Exportar / Mover toma activa a nueva pista · Desempaquetar en pistas independientes ⌃⇧⌘U / (silenciar inactivo) ⌃⌥⇧⌘U / con el mismo canal ⌃⌘U / en alternativas de pista — ✓ Compilación de deslizamiento rápido ⌥Q

## Track Stacks (⇧⌘D)
Diálogo modal que oscurece la ventana: ◉ Pila de carpetas («silenciar, aplicar solos y controlar el volumen desde la pista principal») ○ Pila de suma («funciona como un subgrupo de mezcla y se puede guardar como un patch»), con Detalles desplegable.
- La pista principal tiene flecha para plegar; las subpistas aparecen con sangría. Plegada, muestra un resumen de los pasajes («*Aux 4»)
- En el mezclador las subpistas quedan enmarcadas junto a la principal, con una flecha ›

## Reordenar pistas
Al arrastrar una cabecera, las demás se apartan en vivo y dejan un hueco oscuro en el destino; la cabecera arrastrada va semitransparente bajo el puntero. Los pasajes no se mueven hasta soltar.

## Solo y silencio
- **S** se pone amarillo. En los demás canales la **M parpadea** en azul claro (silencio implícito), distinta de la M con fondo azul (silencio real)

## Paneles
- El editor (E), el mezclador (X), Smart Controls (B), la Biblioteca (Y) y los paneles derechos se acoplan y **redimensionan** el área Pistas; ninguno la tapa
- El panel con el foco lleva un borde azul fino
- Con pistas vacías, el área muestra «Arrastra aquí pasajes para crear pistas de audio / instrumento» durante el arrastre
