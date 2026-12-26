# Automatización, ajustes y exportación

## Automatización
### Mostrarla
Botón de la barra de Pistas (curva con puntos). Los pasajes se oscurecen, la forma de onda queda de fondo y la curva se dibuja encima. Cada cabecera de pista gana:
- botón **Pista** (azul), que alterna con **Pasaje**: la automatización pertenece a la pista o viaja dentro del pasaje. Al pasar el puntero muestra un botón de encendido
- menú de modo (Read), menú de parámetro (Volumen) y valor actual («-15,6 dB»)
- flecha › que despliega carriles adicionales debajo (el primero añadido fue Pan), cada uno con su menú de parámetro y valor

### Modos (menú del canal)
Read ✓ · Touch · Latch · Write — Automatización de grabación con pasajes de audio — Acortar · Relativo

### Menú de parámetro
Visor desactivado ⇧⌘Y · Pasar ⌘Y
- **Automatización**: Smart Controls ▸ · Volumen · Principal ▸ · un submenú por módulo insertado («1 Drum Kit ▸», «2 Channel EQ ▸», «3 ChromaGlow ▸», «4 Channel EQ ▸»)
- **MIDI**: Canal MIDI ▸ · Volumen MIDI · Panorámica MIDI · Modulation · Expression · Sustain · Control MIDI 0-63 ▸ · Control MIDI 64-127 ▸ · Inflexión tono · Aftertouch · Cambio de programa
- **Usado**: los que ya tienen datos (Volumen ✓)

### Editar
- El primer clic sobre la zona crea un punto al inicio del proyecto con el valor actual; los siguientes crean puntos sobre la línea. Read pasa a tener fondo verde cuando hay datos
- Arrastrar un tramo de línea en vertical lo mueve; la etiqueta emergente muestra Posición (5 4 1 161) y Volumen (-13,9 dB), y una guía vertical marca el punto. Durante el arrastre la línea es blanca (seleccionada); después, amarilla
- El valor de la cabecera sigue al cabezal: en mitad de la rampa indicaba -1,8 dB
- Con **Pasaje** en una pista de Session Player el parámetro inicial es Velocidad de nota y cada nota es un punto verde
- Curvar tramos con ⌃⇧arrastrar: **no verificado** (mi intento se hizo cuando aún no había dos puntos con valores distintos)

### Menú contextual sobre la automatización
✓ Volumen · Parámetro de automatización ▸ — ✓ No mover nunca la automatización de pista con los pasajes · Mover siempre… · Preguntar si quieres mover… · ✓ Incluir estelas de automatización de pista del pasaje, si es posible — Ajustar automatización · Ajustes de automatización… ⌥A

## Ajustes de la app (⌘,)
Ventana con iconos: General · Audio · Grabación · MIDI · Partitura · Vídeo · Automatización · Superficies de control · Visualización · Mis datos · Avanzado. Cambia de alto según la pestaña.

### General ▸ Gestión del proyecto
Acción de arranque: Seleccionar una plantilla ▾ · Plantilla por omisión (deshabilitada con esa acción) · ☑ Al abrir un proyecto, preguntar si se debería cerrar el proyecto actual · ☑ Exportar el comando del archivo MIDI guarda un solo pasaje como archivo en formato 0 · Copia de seguridad automática: Últimas 10 versiones alternativas ▾ · Ítems recientes: Ajuste por omisión del sistema ▾

(Los valores son los que tenía esta instalación; algunos pueden no ser los de fábrica.)

### General ▸ Edición
Número de pasos que se pueden deshacer: 100 · ☑ Las ediciones a la plantilla Groove actualizan inmediatamente todos los pasajes asociados · ☑ Crear nuevos pasajes después de dividir loops · ☑ Seleccionar pasajes de la selección de pistas · ☐ Seleccionar las pistas de la selección de pasajes/marquesina · Botón derecho del ratón: Abre el menú de función rápida ▾ · ☑ Activar trackpad Force Touch · Puntero en pistas proporciona: ☐ Zonas de clic de Fundido, ☐ de Marquesina, ☐ de deslizamiento rápido y edición de tomas · Limitar arrastre a una dirección en: ☐ Editor de teclado y de partituras, ☐ Área Pistas · Doble clic en un pasaje MIDI abre: Editor de teclado ▾ · ☑ Acortamiento de límites de pasaje (editor de teclado)

### General ▸ Ciclo, Seguimiento, Notificaciones, Accesibilidad
- **Ciclo**: Preprocesamiento de ciclo: Desactivado ▾ · ☐ Algoritmo de ciclo suave
- **Seguimiento**: ☑ Capturar al iniciar la reproducción · ☑ Seguir al mover el cursor de reproducción · ☐ Seguir contenido por posición si Seguir y Enlazar están activadas (también por editor, con ⌃clic en su botón Seguir)
- **Notificaciones**: tabla Texto / Botón activado con los avisos marcados «No volver a mostrar»; Restablecer las advertencias seleccionadas / todas
- **Accesibilidad** (VoiceOver): ☑ Reproducción · ☐ Grabación · ☑ Barrido · ☐ Abrir ventanas de módulos en la visualización de controles por omisión

### Audio
- **Dispositivos**: ☑ Core Audio activado · Dispositivo de salida ▾ · de entrada ▾ · Tamaño del búfer de E/S: 128 samples ▾ · Latencia resultante (texto: «Roundtrip de 6,4 ms (2,9 ms de salida)») · Retardo de grabación: 0 samples · Subprocesos: Automático ▾ · Procesar intervalo de búfer: Mediano ▾ · Multiprocesamiento: Pistas de reproducción y en directo ▾ · Suma: Precisión alta (64 bits) ▾ · Aplicar
- **General**: ☑ Mostrar mensaje de sobrecarga del motor de audio · Automatización de alta precisión: Volumen, Panorámica, Envíos, Módulo… ▾ · **La asignación automática de bus usa: Todos los buses ▾** · ☑ Monitorización software · ☑ Monitorización de entrada solo en la pista activa y cuando la monitorización está activada · ☐ Nivel de monitorización independiente de canales activados para grabación · Nivel de atenuación -20 dB · *Latencia de módulos*: Compensación: Todo ▾ · ☑ Pre-roll de reproducción · ☐ Modo de monitorización de baja latencia · Límite 5 ms
- **Sampler** ▸ Varios: Almacenamiento de samples: Original · Buscar samples en: Volúmenes locales · Leer tónica desde: Archivo/Análisis · Tónica en nombre de archivo: Automático · ☑ Conservar los samples comunes al cambiar de proyecto. ▸ Memoria virtual (no abierta)
- **Edición**: *Fundidos para compilación de tomas y fusión*: Tiempo 20 ms, Curva 0 · *Barrido*: ☐ Barrido con audio en Pistas · Velocidad máxima: Normal · Respuesta: Normal
- **Asignaciones de E/S** ▸ Salida: Estéreo Salida 1-2, ☐ Duplicado; Surround Mostrar como 5.1 (ITU 775), Inicializar Por omisión/ITU/WG-4, y un menú de salida por altavoz (izq., centro, der., LFE, surround, superiores). ▸ Extensiones de bounce y ▸ Entrada (no abiertas)
- **Editor de archivos**: ☑ Avisar antes de procesar una función mediante el comando de teclado · ☐ Borrar historial Deshacer al cerrar · ☑ Grabar cambios de selección en historial · ☐ Grabar operaciones Normalizar · Pasos: 5 · Editor de samples externo [Seleccionar…] [Eliminar]
- **MP3**: 320 kbps mono y estéreo · ☐ VBR · Calidad (con VBR) · ☑ Usar la mejor codificación · ☑ Filtrar por debajo de 10 Hz · Modo estéreo: joint

### Grabación
Tipo de archivo: AIFF ▾ · Profundidad: 24 bits ▾ · *Grabaciones superpuestas*: Ciclo desactivado: MIDI Fusionar / Audio Crear carpeta de tomas · Ciclo activado: igual · Reemplazar: Borrado de pasaje · [Ajustes de grabación del proyecto…]

### MIDI
- **General**: ☐ MIDI 2.0 · ☑ Un mensaje externo de detención finaliza la grabación · [Reiniciar todos los drivers MIDI] · *Controles de articulaciones*: MIDI remoto Desactivado/Global · Canal MIDI Todo/Global · Desplazamiento de octava 0/Por canal
- **Mensajes de reinicio**: Instrumentos de software ☑ CC 64, 4, 2, 1, Aftertouch, Inflexión. MIDI externo: ☐ CC 123 · ☐ CC 121 · ☑ 64, 4, 2, 1, Aftertouch, Inflexión · ☐ Enviar ajustes de instrumentos utilizados
- **Sincronizar**: Retardo de todas las salidas 0 ms · MTC: retardo en elección 0 fotogramas, transmisión 0 ms · MMC usa: Mensajes estándar · ID salida/entrada Todo · Locate al ☑ pulsar Detener dos veces ☑ arrastrar pasajes ☐ activación de grabación
- **Entradas**: tabla de puertos con casilla (Entrada virtual de Logic Pro, Auto Sampler)

### Partitura, Vídeo
- **Partitura**: ☑ Mostrar la selección de pasajes en color · ☐ distancias en pulgadas · Doble clic abre: Atributos de nota · Color de la selección (verde) [Restablecer] · Herramienta Cámara escribe en ◉ Portapapeles ○ PDF · ☐ Dividir automáticamente notas con estilos polifónicos (C3)
- **Vídeo**: De vídeo a proyecto 0 cuartos de fotograma · Resolución de caché Media · Tamaño máximo 40 MB · ☐ Usar la salida de audio de Logic Pro · ☐ Bloquear la ventana de vídeo al cambiar distribuciones

### Automatización
Mover la automatización de pista con los pasajes: Nunca ▾ · ☑ Incluir estelas · ☑ Crear nodo al cortar en valores constantes · Herramienta Lápiz: Mantener Opción para edición escalonada ▾ · Desplazamiento de ajuste -5 tics · **Tiempo de acceso 200 ms** · **El modo Write cambia a: Touch** · Escribir para ☑ Volumen ☑ Panorámica ☑ Silenciar ☑ Envío ☑ Módulo ☐ Solo · Acceso rápido ◉ Desactivado, [Recordar mensaje] [Editar…]

### Superficies de control
- **General**: ☐ Desactivar todo en segundo plano · Resolución de controles relativos 128 · Ancho de banda MIDI 50 % · ☐ Al tocar un fader se selecciona la pista · ☑ sigue la selección de pistas · ☐ Jog depende del zoom · ☑ Modo de elección · ☑ Botones luminosos Silenciar y Solo · Varios controles por parámetro 2 · unidades de valor
- **Etiquetas de ayuda**: nombres largos de nombre y valor · Duración 2,0 s · información de varios parámetros, al seleccionar pistas, al editar el volumen
- **Controladores MIDI**: tabla Automático / Fabricante / Modelo. Botones Asignación de controladores… y Configuración…

### Visualización
- **General**: Aspecto: Ajuste del sistema ▾ · ☐ Menús locales grandes · ☐ Inspectores grandes · ☐ Cursor de reproducción ancho · ☑ Etiquetas de ayuda · ☐ ritmos y tiempos en etiquetas · ☐ valores por omisión · **☑ Mostrar animaciones** · Do central C3 (Yamaha) · Tiempo SMPTE/EBU con subfotogramas, ☐ Ceros como espacios · Tempo bpm · Formato del reloj 1 1 1 1 · Datos MIDI 1.0
- **Pistas**: ☐ Mostrar número de pista o compás al desplazar · Color de la pista Estático · del pasaje Individual · del marcador Estático · Fondo Oscuro · Líneas de parrilla ☑ Automático · ☐ Loops sombreados · ☑ Botón «+» junto a pasajes de Session Player
- **Mezclador**: ☑ Abrir la ventana de módulos al insertar · ☑ Módulos recientes en el menú · **Medidores**: retención de pico 800 ms · retorno IEC tipo I (11,8 dB/s) · orden Is I C D Ds LFE
- **Editores**: ☐ Fondo brillante (editor de teclado)

### Mis datos, Avanzado
- **Mis datos**: compositor, artista, álbum, playlist
- **Avanzado**: ☑ Activar todas las funciones. Al apagarlo queda el modo simplificado, sin personalización de comandos, historial de deshacer, editores de lista, comp rápido, bounce in situ, explorador de audio, surround ni grupos

## Ajustes del proyecto (Archivo ▸ Ajustes del proyecto ▸)
Submenú: General… · Audio… · Grabación… · Tempo inteligente… · MIDI… · Partitura… · Vídeo… · Sincronización… · Metrónomo… · Afinación… · Componentes… — Importar ajustes de proyecto… El icono de Tempo inteligente muestra el tempo actual («120 AUTO»).

- **General**: ☑ Usar parrilla musical · ☑ Cargar solo los módulos necesarios para la reproducción · ☑ Restablecer el estado de grabación activada de las pistas de instrumento · ☑ **La automatización de los pasajes tiene prioridad sobre la de pista** · ☐ Usar valor de parámetro predefinido para pasajes sin automatización
- **Audio ▸ General**: Frec. de muestreo 44,1 kHz · Audio espacial Desactivado (aquí se activa Dolby Atmos) · Formato surround 5.1 (ITU 775) · Ley de panoramización **-3 dB compensados** · ☐ Aplicar compensación a equilibradores estéreo · Apple Loops ☑ Calidad alta
- **Audio ▸ Canales**: ☑ Gestión automática de objetos de canal · ☑ Asignación automática de nombres
- **Grabación**: ◉ Compás de entrada 1 compás ○ Pre-roll 0 s · ☐ Permitir grabación de cambios de tempo · ☐ Colorear tomas automáticamente · MIDI ☑ Reducir datos ☑ Borrar duplicados · Ruta: Proyecto [Definir…] [Proyecto]
- **Tempo inteligente**: Modo Conservar tempo del proyecto ▾ (o Adaptar / Automático) · Flex y seguir para nuevas grabaciones: Desactivado, para importados: Desactivado, cada uno con ☐ Acortar inicio · ☐ Crear grupo de edición en conjuntos multipista · Resolución de tempo exportado: Suavizado · Tempo libre: Preguntar
- **MIDI ▸ General**: enviar tras cargar ☐ Ajustes MIDI ☐ Valores de fader ☐ CC 7/10 · ☐ SysEx con MIDI Thru · Instrumento sin MIDI Thru: Sin salida
- **MIDI ▸ Filtro de entrada**: ☐ Notas, Cambios de programa, Inflexión, Control, Aftertouch, Aftertouch polifónico, SysEx
- **MIDI ▸ Captura** (*chase*): ☐ Notas (Sostenido, canales sin transposición) · ☑ Programa · ☑ Inflexión · ☑ Control 0-15, 64-71, demás · ☑ Aftertouch y polifónico · ☑ SysEx · ☐ Metaeventos de texto · ☑ Canales independientes · ☑ En salto de ciclo (☐ Notas) · ☐ Reinicialización total antes
- **MIDI ▸ Longitud de los clips**: ☐ Aftertouch a cero · Inflexión central · CC 1, 2, 4 a cero · CC 11 al máximo
- **Vídeo**: Posición (Vídeo, Pasaje) · Límites (Inicio, Fin, Longitud) · Volumen, Silenciar
- **Sincronización ▸ General**: Modo Interno · ☐ Activar automáticamente Sincronización externa · 25 fps · ☑ Detectar formato MTC · Validar MTC Siempre · Compás 1 1 1 1 = SMPTE 01:00:00:00.00 · ☐ desplazamiento visual independiente
- **Sincronización ▸ Audio**: indicadores MTC, Frecuencia y Desviación · Core Audio: MTC continuo. **▸ MIDI**: tabla Destino / Reloj / Retardo / PDC / MTC / MMC, Modo Reloj, Inicio del reloj, ☐ Transmitir y ☐ Escuchar MMC. **▸ Unitor**: SMPTE Read/Generar, LTC/VITC, formato TV, código visible
- **Metrónomo**: ☑ Modo simple · Clic durante grabación (Solo en compás de entrada) y durante reproducción (deshabilitados en modo simple) · ☑ Clics polifónicos · ☑ Clic de audio (Klopfgeist): Compás G5/127, Grupo D#5/119, Tiempo C5/112, ☐ División C2/60 · Metrónomo MIDI: canal 10, C#1, 112/88/68/52 · Tono, Volumen, Salida 1-2, Puerto No
- **Afinación**: 0,0 cent (440,0 Hz) · Tabla ◉ Temperamento igual ○ Fija (Tipo, Tónica) ○ Usuario (12 notas editables sobre teclado, Expansión superior/inferior, Exportar) ○ Hermode Tuning (Tipo, Profundidad)
- **Componentes**: copiar en el proyecto ☐ audio, ☐ Sampler, ☑ Alchemy (fijo), ☐ Ultrabeat, ☐ respuestas de Space Designer, ☐ vídeo, ☐ biblioteca de Apple

### Partitura
Pestañas: Global · Números y nombres · Tablatura · Acordes y parrillas · Claves y compases · Disposición · Significado MIDI · Colores
- **Global**: márgenes de Partitura y Parte (0,50 cm), Espacio de cabecera 1,00, Distancia de línea, Máximo compases/línea 0, Espaciado constante/proporcional/entre barras 16, Inclinación de barrado 4 (1–4), Pedal 144 · ☑ Justificar el último pentagrama · ☑ Ocultar pasajes silenciados · ☑ Rellenar vacíos · ☑ Añadir espacio de paréntesis · tipo de letra Internal
- **Colores**: tono ◉ Diatónico ○ Cromático (teclado de colores) · velocidad en 8 pasos (1, 17, 33, 49, 65, 81, 97, 113) · ☐ Alteraciones, Puntos, Ligaduras, Silencios · Paleta de usuario Color 0–15 · [Por omisión]
- **Números y nombres**: ☑ Números de página (posición Alternativo/Superior, Desplazamiento 0, distancias 0,05 cm, ☐ Ocultar en la primera, tipo Times 12, ☐ Prefijo) · ☑ Números de compás (En la línea de compás, vertical 32, Paso 4, Desplazamiento 0, Iniciar con 1, Times 10, ☐ Seguir tamaño del pentagrama, ☐ Contar varios silencios, ☐ dobles barras, ☐ Solo superior/inferior) · ☑ Nombres de instrumento (Al lado de los pentagramas, Izquierda, primero completos, otros cortos)
- **Tablatura**: tabla Nombre / Cuerdas / Asignar / 1–8 (Guitarra E1 A1 D2 G2 B2 E3; variantes en re, sol, sol grave, re7, do sol, do re; Bajo 4, 5/Do, 5/Si, 6/Do…) · Estilo de cabeza (4 opciones) · Cuerda grave · Rasgueo · Marcas: P.M., let ring, slap
- **Acordes y parrillas**: tipos Times 14/10/8 · Posición de aspas · Escala de alteración 0 · Idioma Romano localizado · Alineación · Escalas Reducido 75, Normal 100, Ampliado 125 % · Mostrar dedos · Mínimo de trastes 5 · Cejilla · Pulgar · ☐ Zurdo
- **Claves y compases**: Claves y Armaduras: Todos los pentagramas · ☑ advertencias en saltos de línea · Claves menores -2 · ☑ Transposición automática · ☐ Minimizar alteraciones · ☑ Naturales · ☐ Alteraciones de adorno · Compases: Primer pentagrama de la página 1 · Símbolos de octava 8va, 8va bassa, Loco, 15ma, 15ma bassa
- **Disposición**: grosores (pentagrama, plicas, adicionales, compás 2; fin 12; corchetes, cuadros, crescendos 2) · Ligados · Ligaduras 2/5/6 · Espaciado inicio 12, final 16, puntillo 5/3, alteración 0/0 · Longitud de plica 7
- **Significado MIDI**: 16 símbolos de articulación con Velocidad y Longitud (100 %)

## Ventana Comandos de teclado (⌥K)
«Asignaciones de comandos de teclado – Inglés (EE. UU.)». Los 2.112 comandos están en [11-comandos-teclado.md](11-comandos-teclado.md).
- Menú ⋯: Preajustes ▸ · Importar… · Importar a la selección… · Guardar · Guardar como… · Copiar en el portapapeles — Expandir todo · Contraer todo · Ir a la selección — Inicializar todos / selección / elementos no usados
- Filtros: Todo · Usado · Tonalidad · Touch Bar · No utilizado; botones Personalizado y Uso múltiple; buscador
- Tabla Comando / Tecla / Touch Bar / Superficie de control, con iconos junto a la tecla: capas (uso múltiple), teclado numérico y aviso naranja (conflicto)
- Panel: Tecla [Aprender por etiqueta] [Aprender por posición] [Eliminar] · Touch Bar (Botón, Etiqueta, Color) [Memorizar] [Eliminar] · Superficie [Aprender nueva asignación] [Eliminar]

## Exportación
### Bounce del proyecto (⌘B): «Realizar bounce de "Output 1-2"»
- Destinos (varios a la vez): ☑ PCM · ☐ MP3 · ☐ M4A: AAC · ☐ Grabar en CD/DVD. Al elegir uno cambia el panel derecho
- Común: Inicio 1 1 1 1 · Fin 129 1 1 1 · Modo Automático ✓ / Sin conexión / Tiempo real · ☐ Bounce de segundo paso de ciclo (solo con ciclo) · ☑ Incluir cola de audio · ☑ Incluir información de tempo · Normalizar Desactivado ✓ / Solo protección contra sobrecarga / Activado · texto de espacio y duración («Requiere 68,4 MB… (Duración 4:16)»)
- **PCM**: AIFF / Wave ✓ / CAF · 24 bits · 44 100 · Entrelazado · Dithering No ✓ / POW-r #1 (Dithering) / #2 / #3 (Noise Shaping) / UV22HR (gris) · ☐ Realizar bounce surround · ☐ Añadir al proyecto · ☐ Añadir a Música
- **MP3**: 320 kbps mono y estéreo · ☐ VBR · Calidad · ☑ mejor codificación · ☑ Filtrar < 10 Hz · Estéreo joint · ☐ Etiquetas ID3 [Ajustes…] · ☐ Añadir a Música
- **M4A: AAC**: Codificación AAC ▾ · 128 kbps · ☐ VBR · ☐ Añadir a Música
- **CD/DVD**: Modo CDDA ▾ · ☐ Solo simular escritura · ☐ multisesión · Dispositivo · Velocidad · Dithering · Estado del soporte

### Exportar todas las pistas como archivos de audio (⇧⌘E)
Panel de guardado con opciones: Intervalo: Acortar silencio al final del archivo ▾ · Formato WAVE ▾ · 16 bits ▾ · Instrumentos multisalida: Un archivo por pista · ☐ Desactivar módulos de efecto · ☐ Incluir cola · ☐ Incluir automatización de volumen/balance · ☑ Incluir información de tempo · Normalizar: Solo protección contra sobrecarga ▾ · ☐ Añadir al explorador del proyecto.
**Modelo de nombres** por fichas arrastrables: Personalizado, Nombre del proyecto, Nombre de pista, Número de pista, Intervalo de compases, Intervalo de tiempo, Incremento, Año, Mes, Día, Hora, Minuto, Segundo; con ejemplo en vivo («#default.wav»).

## Paneles de la ventana principal
### Smart Controls (B)
Barra: inspector · Pista / Maestro ▾ · Comparar · **Controles / Ecualizador** · botón de arpegiador a la derecha. El aspecto depende del patch: en 60s Songwriter Drums es un panel de madera con MIX (Kick, Snare, Toms, Hi-Hat, Cymbals, Percussion, cada uno con luz de encendido), COMPRESSION (Squeeze, On) y EFFECTS (Tone, Dampen).
- Inspector: diseño «Smart Controls automáticos» ▾, nombre del control elegido, › Asociación de parámetros [⋯] [Recordar], › Asignación externa [Recordar]
- Ecualizador: el Channel EQ del canal incrustado (Analyzer POST, Q-Couple, HQ, Processing, Gain)

### Exploradores (F)
Pestañas **Proyecto** y **Todos los archivos**. Proyecto: menús Archivo de audio, Edición, Visualización; columnas Nombre, Información, bpm, Longitud del pasaje. Cada archivo se despliega en sus pasajes, con miniatura de onda, candado y ancla. Abajo: escuchar, ciclo y volumen.

### Bloc de notas
Pestañas **Proyecto** y **Pista**, botón Aa (tipografía) y Editar.

### Pistas globales (G)
Arreglo ⊕ · Marcador ⊕ · Tempo (escala 100/120/140, línea azul con punto en 120) · Compás ⊕ (muestra 4/4 y Do) · Acorde ⊕.

### Grupos
Ranura Grupo ▸ Abrir ajustes de grupo… · Sin grupo ✓ · Grupo 1: (nuevo). Al crearlo, la ranura muestra «1» en amarillo y aparece la sección Grupos en el inspector con el nombre en edición.
- ☑ Grupos activos · tabla N.º / Activado / Nombre / O (ocultar)
- Ajustes: ☐ Edición (Selección) y ☐ Cuantización bloq. (audio) · ☐ Alternativas de pista · ☑ Modo de automatización · ☑ Volumen ☐ Panorámica ☑ Silenciar ☐ Solo ☐ Entrada ☐ Grabar · ☐ Envío 1–8 · ☐ Color ☐ Zoom de pista ☐ Ocultar
- Menú ⋯: Nuevo · Eliminar · Eliminar elementos no utilizados · Seleccionar miembros · Añadir / Eliminar canales seleccionados — Copiar ajustes · Pegar · Convertir en ajustes por omisión

### Mastering Assistant (Mezcla ▸ Asistente de masterización…, o ranura Mastering de Stereo Out)
Primero analiza el proyecto con barra de progreso (⌘. cancela); luego se abre el módulo:
- Character: Clean / Valve / Punch / Transparent
- Curva Auto EQ calculada (20 Hz–20 kHz, ±12 dB) con deslizador de cantidad (100 %) y tres puntos de Custom EQ
- Dynamics: Loudness, Excite · True Peak · LUFS M/S/I · LU Range · Start / Reset
- Spread: Width · Correlation (-1 a +1)
- Reanalyze · Bypass · Loudness Compensation

## Dolby Atmos
- Mezcla ▸ Dolby Atmos… abre Ajustes del proyecto ▸ Audio. Audio espacial: Desactivado / Dolby Atmos. Aviso: «El proyecto se convertirá a formato surround 7.1.2 para mezclas en audio espacial» (Aceptar, Cancelar, ☐ No volver a preguntar)
- Al aceptar: el formato pasa a 7.1.2; la salida de los canales cambia a **Surround**, la panorámica a un potenciómetro surround con punto verde, el canal de salida pasa a ser **Master** y su ranura Mastering la ocupa el módulo **Atmos**
- Volver a Desactivado **no** devuelve los canales a estéreo; ⌘Z sí
- Menú del panoramizador: Balance estéreo · Balance ✓ · Control de balance biaural (los tres grises) · Control de balance de objeto 3D
- **Surround Panner** (doble clic): Angle, Diversity, Elevation, Spread +90°; círculo con los altavoces alrededor y los puntos L / centro / R; Planar / Spherical; Center Level 0.0 dB, LFE Level Mute
- **3D Object Panner**: salida del canal «Object»; Left/Right, Back/Front +1.000, Elevation, Size 0, Spread; vista superior (Front/Back/Left/Right con cabeza) y vista de altura (Top / Ear Level)
- **Módulo Dolby Atmos** en Master: sala 3D con cabeza; vistas Angle ✓, Left, Top, Right, Back, Custom. *Monitoring Format*: Binaural — Dolby Renderer, Apple Renderer (Standard ✓ / Personalized Spatial Audio Profile, y con Head Tracking en gris); Speakers — Renderer for Built-In Speakers (gris), 2.0, 5.1, 7.1, 5.1.2, 5.1.4, 7.1.4. El botón de lista muestra **Binaural Renderer | Downmix & Trim**, los canales del Surround Bed y los 3D Objects con distancia (Off, Mid…), y el recuento «Input Object Channels 2 of 118»
