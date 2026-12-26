# Ventana principal (Pistas)

## Creación de proyecto
- Selector «Seleccionar un proyecto»: Nuevo proyecto · Recientes · Parrillas de Live Loops · Tutoriales · Proyectos de demostración · Plantillas de proyectos · Mis plantillas.
- Nuevo proyecto: «Proyecto vacío» o «Live Loops». Botones: Abrir un proyecto existente… · Cancelar · Seleccionar.
- Detalles (desplegable): Usar parrilla musical · Tempo (con botón Marcar para tap tempo) · Armadura · Compás · Dispositivo de entrada / salida · Frecuencia de muestreo · Frecuencia de fotogramas · Audio espacial · Formato surround.

## Hoja «Crear nueva pista»
- Cuatro tarjetas con color propio: MIDI (verde), Patrón (morado), Session Player (dorado), Audio (azul).
  - MIDI y Patrón: Instrumento software · MIDI externo
  - Session Player: Drummer · Bass Player · Keyboard Player
  - Audio: Micrófono o línea · Guitarra o bajo
- La tarjeta elegida se resalta con borde y botón de su color.
- Detalles (instrumento): Instrumento · Multitímbricas (n.º de partes) · Abrir biblioteca · Salida de audio · Ascendente · Dispositivo. Pie: Número de pistas que crear.

## Disposición general, de izquierda a derecha
Biblioteca → Inspector → cabeceras de pista → área de Pistas. Arriba, barra de controles; debajo, barra de herramientas opcional. Los paneles laterales empujan el contenido, no lo tapan. El área con foco lleva un borde azul fino.

## Barra de controles
- Izquierda: Biblioteca · Inspector · Ayuda rápida · Barra de herramientas · Smart Controls · Mezclador · Editores
- Centro: Retroceder · Avanzar · Detener · Reproducir · Grabar · Grabación de tempo libre · Ciclo · LCD · Reemplazar · Afinador · Solo · Compás de entrada (1234) · Metrónomo · Volumen maestro
- Derecha: Editores de lista · Blocs de notas · Explorador de loops · Exploradores
- Menú contextual: Personalizar barra de controles y pantalla… · Aplicar ajustes por omisión · Guardar como ajustes por omisión

### LCD
- Muestra compás y tiempo, tempo (con modo «Conservar»), compás y armadura.
- Modos: Tiempos y proyecto · Tiempos y proyecto (grande) · Tiempos y duración · Tiempos y duración (grande) · Tiempos · Duración · Personalizado.
- También: Abrir visualización de tiempos gigante · Abrir visualización de duración gigante · Utilizar desplazamiento de visualización SMPTE.

### Panel de personalización (globo anclado al LCD, cuatro columnas)
- **Vistas**: Biblioteca, Inspector, Ayuda rápida, Barra de herramientas, Smart Controls, Mezclador, Editores, Editores de lista, Bloc de notas, Apple Loops, Exploradores (todas activas).
- **Transporte**: activas Retroceso/retroceso rápido, Avance/avance rápido, Detener, Reproducir, Grabar, Grabación de tempo libre, Ciclo. Inactivas: Ir al inicio, a la posición, a localizador izquierdo / derecho, al inicio de la selección; Reproducir desde el inicio, el borde izquierdo de la ventana, el localizador izquierdo / derecho, la selección; Pausa; Capturar grabación; Omitir ciclo.
- **LCD** (editable en modo Personalizado): Posiciones, Localizadores (izquierda/derecha o izquierda/duración), Frecuencia de muestreo o localizadores de pinchazo, Velocidad variable, Tempo, Compás/división, Armadura/final del proyecto, Actividad MIDI, Medidor de rendimiento.
- **Modos y funciones**: activas Reemplazar, Afinador, Solo, Compás de entrada, Sonido del metrónomo, Volumen maestro. Inactivas: Sincronizar, Pinchazo preprogramado, Fijar localizador de inicio/fin de pinchazo en el cursor, Monitorización software, Monitorización de entrada automática, Medición pre-fader, Modo de baja latencia, Fijar localizadores en el cursor / numéricamente, Desplazar localizadores la longitud del ciclo.
- Botones: Aplicar ajustes por omisión · Guardar como ajuste por omisión · Restaurar.

## Barra de herramientas (⌃⌥⌘T)
Icono sobre etiqueta: Articulación · Zoom de pista · Repetición de nota · Borrar espacios en blanco · Dividir por cursor de reproducción · Dividir por localizadores · Bounce de pasajes · Valor de empuje (con selector) · Repetir sección · Cortar sección · Insertar sección · Insertar silencio · Fijar localizadores · Zoom · Colores · » (desbordamiento).

## Barra de menús local del área de Pistas
Subir un nivel · Edición · Funciones · Visualización · Live Loops / Pistas · Automatización · Flex · Catch (seguir cursor) · Herramienta clic izquierdo · Herramienta ⌘-clic · Ajuste/Arrastre · Zoom de onda · Zoom automático vertical y horizontal · deslizadores de zoom.
Si la ventana es ancha, Ajuste y Arrastre aparecen como dos menús separados; si es estrecha, se agrupan en «⋯».

### Funciones
Crear pasaje MIDI · Crear pasaje de patrón · Crear pasaje de «Session Player»
Renombrar pasajes/celdas/eventos ⇧N · Asignar nombres por nombre de pista ⌥⇧N · Asignar nombre a pista por pasaje ⌥⇧⌘N · Colorear pasajes por color de pista ⌥⇧C · Colorear pista por color de pasaje ⌥⇧⌘C
Divisor de stems… · Procesamiento basado en la selección… ⌥⇧P · Volver a aplicar ⌃⌥P · Eliminar silencio de pasaje de audio… ⌃X · Normalizar ganancia de pasaje… ⌃⌥G · Volver a aplicar normalización ⌃G · Aplicar fundido por omisión ⌃⌥X · Volver a aplicar el último fundido ⌥⇧X · Eliminar fundidos / de entrada / fundido / de salida · Mostrar archivo en el Finder ⇧⌘R
Parámetros de pasajes MIDI ▸ · Transformación MIDI ▸ · Alias de pasaje ▸ · Insertar ajustes de instrumento MIDI como eventos
Bloquear posición SMPTE ⌘↓ · Desbloquear ⌘↑ · Carpeta ▸

### Visualización
Enlace ▸ · Aplicar zoom a pista activa ⌃Z · Restablecer zoom individual de pista ⌃⌥⌘⌫
Live Loops: Intentar mantener las celdas cuadradas al hacer zoom ✓ · Mostrar las posiciones iniciales como desviaciones · Mostrar la longitud como una posición · Posición y resolución de la longitud ▸
Pistas: Regla secundaria ⌃⌥⌘R · Regla de marquesina · Líneas de parrilla en segundo plano ✓ · Acordes ✓ · Desplazar vista durante reproducción ⌃`

### Herramientas (17)
Puntero (por omisión) · Lápiz · Borrador · Texto · Tijeras · Unir · Solo · Silenciar · Zoom · Fundido · Selección de automatización · Curva de automatización · Marquesina (por omisión con ⌘) · Flex · Ganancia · Deslizar · Rotar

### Ajuste
Alinear con cuadrícula ✓ ⌘G · Inteligente ✓ · Compás · Tiempo · División · Tics · Fotogramas · Cuartos de fotograma · Samples
Ajustar pasajes a valor absoluto / relativo ✓ · Ajustar pasajes de audio con Flex al primer tiempo fuerte ✓ · Ajustar compilación de deslizamiento rápido · Ajustar modificaciones a cruces por cero ⌃0 · Ajustar automatización ▸ · Desplazamiento de ajuste de automatización… · Guías de alineación ⌥⌘G

### Arrastre
Superponer (por omisión) · No superponer · Fundido cruzado · Alinear D · Alinear I

## Biblioteca (Y)
Icono grande del patch · nombre · filtro «Todos los sonidos» · Buscar sonidos · navegador en columnas · pie con acciones ⋯, Restaurar, Eliminar, Guardar…
Al pasar el puntero sobre el icono aparecen flechas anterior/siguiente y un botón de Smart Controls. Las categorías sin descargar llevan icono de descarga.
Categorías de instrumento: Bass, Drum Kit, Electronic Drum Kit, Guitar, Keyboards, Mallet, Orchestral, Percussion, Piano, Quick Sampler, Studio Horns, Studio Strings, Synthesizer, Vintage B3 Organ, Vintage Clav, Vintage Electric Piano, Vintage Mellotron, World, Arpeggiator, Cinematic, Contenido antiguo.

## Inspector (I)
Secciones plegables Pasaje y Pista, y debajo dos canales: el de la pista y su destino (Stereo Out).
- **Pasaje (MIDI)**: Silenciar · Loop · Cuantizar · Q-Swing · Transposición · Fuente del tono · Desplazamiento de velocidad. Más ▸ Retardo · Dinámica · Duración de puerta · Longitud del clip · Partitura · Q-Velocidad · Q-Longitud · Q-Flam · Q-Intervalo · Q-Intensidad. Sin pasaje seleccionado muestra «Valores de pasaje por omisión».
- **Pista (instrumento)**: Icono · Pasaje por omisión · Canal · Entrada MIDI · Entrada MIDI interna · Canal de entrada MIDI · Canal de salida MIDI · Modo bloqueo · Transposición · Desplazamiento de velocidad · Límite clave · Límite de velocidad · Retardo · Sin transposición · No reiniciar · Estilo del pentagrama · Articulaciones.

## Cabecera de pista
Número · icono · nombre · M · S · R · I · volumen (con medidor) · panorámica.
Configuración (⌥T): botones Act./desact., Silenciar ✓, Solo ✓, Proteger, Congelar, Activar grabación ✓, Monitorización de entrada ✓; controles Volumen ✓ y Panorámica ✓; columna «Nombre adicional»; otras: Barras de superficie de control, Números de pista ✓, Compases de colores, Pista de groove, Iconos de pista ✓, Alternativas de pista.

## Pistas globales (G)
Al mostrarlas empujan las pistas hacia abajo: Arreglo · Marcador · Tempo (con curva y escala) · Compás · Acorde. Cada una tiene un botón +.
