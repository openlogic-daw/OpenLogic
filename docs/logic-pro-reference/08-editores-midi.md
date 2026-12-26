# Editores MIDI

Con un pasaje MIDI seleccionado, el panel inferior ofrece tres pestañas: **Editor de teclado · Partitura · Tempo inteligente**. `P` abre el editor de teclado.

## Editor de teclado (piano roll)
### Barra
Edición ▾ · Funciones ▾ · Visualización ▾ · Contraer (naranja) · Automatización (azul) · Entrada MIDI · Salida MIDI (verde ✓) · Reproducir/seguir (azul ✓) · Enlace (amarillo ✓) · herramienta izquierda ▾ · herramienta ⌘ ▾ (lápiz) · indicador de posición y tono («G3 1 3 1 81») · Ajuste: Inteligente ▾ · Zoom automático horizontal · zoom vertical y horizontal
### Inspector local
- Cabecera: icono, nombre y «en la pista …»; con selección, «Una nota seleccionada en …»
- **Cuantizar tiempo (clásico)**: valor + botón Q · Intensidad 100 · Swing 50
- **Cuantizar escala**: nota base (No) · escala · botón Q
- **Velocidad** 80 (deslizador)
### Valores de cuantización
No ⌥⌘Q · Redonda · Blanca · Negra · Corchea · Semicorchea ✓ · Fusa · Semifusa · Tresillo de blancas (1/3), negras (1/6), corcheas (1/12), semicorcheas (1/24), fusas (1/48), semifusas (1/96), garrapateas (1/192) · Semicorchea swing A–F · Corchea swing A–F · Cinquillo/4 · Cinquillo/8 · Septillo · Nonillo · Semicorchea y tresillo de semicorcheas · Semicorchea y tresillo de corcheas · Corchea y tresillo de corcheas
### Escalas
Cromática · Mayor (Jónica) ✓ · Pentatónica mayor · Blues mayor · Lidia · Mixolidia · Mixolidia #11 · Bebop mayor · Bebop dominante · Media-Completa disminuida · Super locria (alterada) · Frigia dominante · Menor natural (eólica) · Pentatónica menor · Menor melódica · Menor armónica · Blues menor · Dórica · Frigia · Locria · Locria 9 · Bebop melódica menor · Bebop armónico menor · Completa-Media disminuida · Mayor/Menor · Sureste asiático · Miyako-Bushi (japonés) · Doble armónica (Bizantina)
### Menú Edición
Deshacer ⌘Z · Rehacer ⇧⌘Z · Historial Deshacer… ⌥⌘Z · Borrar historial Deshacer · Cortar ⌘X · Copiar ⌘C · Pegar ⌘V · Pegar y reemplazar ⇧⌘V · Pegar en la posición original · Eliminar · Seleccionar ▸ · Repetir ▸ · Longitud ▸ · Dividir ▸ · Unir notas ⌘J · Sacar ▸ · Acortar ▸ · Transposición ▸ · Copiar eventos MIDI… · Eliminar eventos MIDI ▸
### Menú Funciones
Tiradores de tiempo ⌃T · Cuantizar notas Q · Descuantizar ⌥⌘Q · Incluir eventos MIDI distintos de nota · Activar/desactivar silenciamiento de notas ⌃M · Convertir pedal de resonancia a duración de nota · Establecer canal MIDI para número de voz · Insertar ajustes de instrumento MIDI como eventos · Transformación MIDI ▸ · Bloquear posición SMPTE ⌘↓ · Desbloquear posición SMPTE ⌘↑
**Transformación MIDI**: Velocidad fija · Tono aleatorio · Velocidad aleatoria · Tono, velocidad, duración aleatorios · Crescendo · Escalar inflexión de tono de 14 bits · Velocidad 200 % · Velocidad 50 % · Añadir realismo · Posición invertida · Tono invertido · Transposición · Velocidad exponencial · Limitador de velocidad · Duración de nota fija · Duración de nota máxima · Duración de nota mínima · Cuantizar duración de nota
### Menú Visualización
Enlace ✓ · Una pista · Pasajes seleccionados ✓ · Ocultar inspector local ⌥⇧I · Nombres de percusión · Etiquetas de nota · Transposición de pasaje ✓ · Establecer color de nota ▸ · Desplazar vista durante reproducción ⌃` · Regla secundaria ⌃⌥⌘R · Mostrar Pistas globales G · Configurar pistas globales… ⌥G · Botones de protección de pista global
### Herramientas
Puntero ✓ · Lápiz · Borrador · Dedo · Tijeras · Unir · Silenciar · Cuantizar · Velocidad · Zoom · Selección de automatización · Curva de automatización · Pincel
### Menú contextual de nota
Definir como nota por omisión · Cortar · Copiar · Pegar y reemplazar · Eliminar · Invertir fase de selección ⇧I · Seleccionar todo lo siguiente ⇧F · Todos los objetos siguientes del mismo tono ⌃⇧F · Seleccionar las mismas subposiciones ⇧P · Seleccionar misma articulación ⇧A · Mismo tono de nota ⇧E · Mismo nombre de nota ⇧S · Notas del mismo color ⇧C · Articulación ▸ · Acortar nota para eliminar superposiciones con adyacentes \ · …con la selección · Acortar final de la nota hasta las notas siguientes (Forzar legato) ⇧\ · …hasta la selección · ambas variantes con superposición · Empujar posición o duración (⌥←/→, ⌥⇧←/→) · Ajustar valor de empuje en ▸ · Transponer +12 / +1 / -1 / -12 (⌥⇧↑, ⌥↑, ⌥↓, ⌥⇧↓) · Colores del pasaje / de velocidad ✓ / de canal MIDI
### Menú contextual del fondo
Crear nota · Pegar ⌘V · Pegar en la posición original · Seleccionar todo ⌘A · Seleccionar notas superpuestas ⇧O · Seleccionar notas silenciadas ⇧M · No seleccionar nada ⇧D · Articulación ▸ · Colores del pasaje / de velocidad ✓ / de canal MIDI · Desplazar vista durante reproducción
### Comportamiento
- ⌘clic con el puntero usa la segunda herramienta: con el lápiz crea una nota de una semicorchea y velocidad 80, la hace sonar y muestra una etiqueta flotante «Tono / Velocidad»
- La nota lleva una línea interior cuya longitud indica la velocidad; el color también depende de ella. Seleccionada se aclara y su tecla se pinta de azul
- **Contraer** muestra solo las filas con notas, más altas y con el nombre del tono a la izquierda
- **Automatización/MIDI**: carril inferior con encendido, Pasaje/Pista, flecha y parámetro (Velocidad de nota por omisión, un punto con línea por nota)
- Menú de parámetro: Visor desactivado ⇧⌘T · Pasar ⌘T · *Automatización*: Smart Controls ▸, Volumen, Principal ▸, 1 Strings ▸ · *MIDI*: Canal MIDI ▸, Volumen MIDI, Panorámica MIDI, Modulation, Expression, Sustain, Control MIDI 0-63 ▸, 64-127 ▸, Velocidad de nota ✓, Inflexión tono, Aftertouch, Cambio de programa… (sigue; final no visto)

## Partitura
### Barra
Subir nivel · Disposición ▾ · Edición ▾ · Funciones ▾ · Visualización ▾ · vista lineal (morado ✓) / envuelta / página · Automatización · Entrada y salida MIDI · Seguir · Enlace · herramientas ▾ · zoom
### Inspector
Filtro: Todos los instrumentos · **Pasaje**: Estilo Sol, Cuantizar 16,24, Interpretación ✓, Síncopas, No superponer ✓, Puntillos máx. 1 · **Evento**: Canal MIDI, Tono, Velocidad, Longitud, Articulación · **Caja de componentes**: grupos de símbolos (notas, pedal, claves, dinámicas, cabezas, articulaciones, ligaduras, alteraciones, compases, barras, adornos, silencios, texto, acordes…)
### Menús
- **Disposición**: Mostrar estilos de pentagrama ⌃⌥⇧S · Mostrar conjuntos de partituras ⌃⌥⇧I · Estilos de texto… · Formato global… ⌃⌥⇧F · Números y nombres… ⌃⌥⇧N · Tablatura… ⌃⌥⇧G · Acordes y parrillas… ⌃⌥⇧C · Claves y compases… ⌃⌥⇧L · Parámetros de disposición ampliada… ⌃⌥⇧X · Significado MIDI… ⌃⌥⇧M · Colores… ⌃⌥⇧O · Biblioteca de parrilla de acordes… · Ajustes de partitura… · Crear conjunto de partituras a partir de la selección · Restaurar disposición de líneas
- **Edición**: Deshacer/Rehacer/Historial · Cortar · Copiar · Pegar · Pegar y reemplazar · Pegar varios ⌥⇧⌘V · Pegar en la posición original · Eliminar · Repetir ▸ · Longitud ▸ · Seleccionar ▸ · Acortar ▸ · Inserción diatónica · Ajuste
- **Funciones**: Cuantización ▸ · Eliminar eventos MIDI ▸ · Eventos de nota ▸ · Copiar eventos MIDI… · Atributos de nota ▸ · Atributos de texto ▸ · Transformación MIDI ▸
- **Visualización**: Enlace ▸ · Colores ▸ · Modo de visualización ▸ · Opciones de visualización de páginas ▸ · Mostrar inspector local ⌥⇧I · Mostrar cabeceras de pasaje · Ir a la página… ⌃/ · Barras de duración ▸ · Guías ▸ · Expandir carpetas ✓ ⌃F · Expandir polifonía ⌃X · Desplazar vista ⌃` · Regla secundaria ⌃⌥⌘R · Mostrar Pistas globales G · Configurar pistas globales… ⌥G · Mostrar nombres de instrumento ⌃⌥⇧N
- **Herramientas**: Puntero ✓ · Lápiz · Borrador · Texto · Disposición · Zoom · Separación de voces · Solo · Silenciar · Redimensionar · Cuantizar · Velocidad · Cámara · Tijeras · Unir · Selección y Curva de automatización
- **Contextual de nota**: Plicas arriba ⌃⌥↑ / abajo ⌃⌥↓ / por omisión · elementos recientes · Articulación ▸ · Alteraciones ▸ · Plicas ▸ · Barrados ▸ · Ligados de articulación automáticos ▸ · Ligaduras ▸ · Síncopas ▸ · Interpretación ▸ · Independiente ▸ · Asignación voz/pentagrama ▸ · Colores ▸ · Repetir eventos… · Corregir las posiciones (y las duraciones) de notas mostradas · Atributos de nota… · Reiniciar Atributos de nota
### Aspecto
Papel crema con el pasaje en blanco; nota seleccionada en verde; cursor verde.

## Tempo inteligente
Sin datos: «El pasaje MIDI seleccionado no contiene información de tempo, tiempo fuerte o compás. Haz clic en Analizar para iniciar la detección de tempo inteligente y abrir el editor de tempo inteligente.» y botón **Analizar**.

## Secuenciador de pasos
Se abre con un pasaje de patrón (violeta en Pistas; al crearlo aquí ocupó 4 compases).
### Barra
Edición ▾ · Funciones ▾ · Visualización ▾ · Explorador de patrones · Inspector local · Entrada/Salida MIDI · Mono (icono de una columna) · **Act./desact.** | **Velocidad / Valor** ▾ · Grabación en directo · Previsualizar · Zoom automático vertical · zoom vertical · ancho de paso
Segunda línea: + ▾ · frecuencia /16 ▾ · dirección → ▾ · rotar pasos izquierda/derecha · incrementar/reducir · nombre del patrón · tonalidad C ▾ · escala Desactivado ▾ · Q · 16 pasos ▾
### Filas
Flecha de despliegue · icono · nombre de nota ▾ · M · S · frecuencia · dirección · rotar · incrementar. Inicialmente C3, B2, A2, G2, F2, E2, D2, C2.
Subfilas al desplegar: Velocidad, Puerta, Ligadura (cada una con su menú de modo).
### Menús
- **Modo de edición**: Velocidad / Valor ✓ · Puerta · Ligadura · Nota · Octava · Loop · Repetir · Probabilidad · Desplazamiento · Frecuencia de paso · Omitir
- **Frecuencia de paso**: 4 · 2 · 1 · /2 · /4 · /8 · /16 ✓ · /32 · /64 · 1T–64T (tresillos) · 1D–64D (puntillo)
- **Dirección**: adelante ✓ ⌃⌥] · atrás ⌃⌥[ · ida y vuelta ⌃⌥P · aleatoria ⌃⌥\
- **Longitud**: 12 · 16 ✓ · 24 · 32 · 36 · 48 · 64 pasos
- **+**: Notas ▸ · Automatización ▸ · Aprender (añadir) ⌥⌘L · Aprender (asignar)
- **Edición**: Deshacer/Rehacer/Historial · Cortar · Copiar · Pegar · Eliminar · Repetir paso ⌘R · Copiar fila ⌃C · Pegar fila ⌃V · Pegar pasos ⌥⇧V · Pegar ajustes de fila ⌃⌥⇧V · Pegar en nueva fila ⌃⇧V · Duplicar fila ⌘D · Eliminar fila ⌘⌫ · Eliminar filas sin usar
- **Funciones**: Opciones de grabación en directo ▸ · Transponer ±1 semitono (⌥↑/⌥↓), ±1 octava (⌥⇧↑/⌥⇧↓) · Transponer a la tonalidad del proyecto · Borrar paso ⌃⌫ · Borrar fila ⌃⌘⌫ · Borrar los valores de fila ▸ · Borrar todos los valores de fila ▸ · Borrar patrón ⌃⇧⌘⌫ · Aleatorizar los valores de fila ▸ · Aleatorizar todos los valores de fila ▸ · Guardar como plantilla de patrón por omisión ⌃⌥⌘D · Restaurar a la plantilla de patrón por omisión ⌃⌥⇧D
- **Visualización**: Aplicar zoom a fila activa ⌃Z · Ajustar modo de edición a ▸ · Explorador de patrones ⌥⇧B · Inspector local ⌥⇧I · Mostrar valores del modo de edición ▸ · Mostrar colores de fila ⌥C · Restaurar a los colores de fila por omisión · Establecer color de paso ▸ · Ordenar filas ▸
- **Contextual de paso**: Cortar · Copiar · Pegar · Repetir · Borrar paso
- **Contextual de fila**: Copiar · Pegar fila / pasos / ajustes de fila · Renombrar · Duplicar · Aleatorizar velocidad · Borrar velocidad · Borrar fila · Eliminar
### Inspector local
- **Patrón**: Duración 16 pasos · Frecuencia /16 · Modo de reproducción (4 iconos) · Swing 50 % (8 / 16 ✓) · Tonalidad C · Cuantizar escala Desactivado · Legato · Canal MIDI 1 · Modo de automatización Latch
- **Fila**: Asignación C3 · Nombre · Frecuencia · Modo de reproducción · Inicio del loop 1 · Fin del loop 16 · Canal MIDI 1 · Modo de automatización Latch
- **Paso**: Act./desact. ✓ · Nota C3 · Velocidad 100 · Puerta 100 % · Repetición de nota 1 · Probabilidad 100 % · Inicio de desviación 0 % · Canal MIDI 1 · Articulación 0 · Duración de recurrencia 1 · Ciclos de recurrencia 1 · Frecuencia /16
### Explorador de patrones
Buscador · User ▸ · Patterns ▸ · Templates ▸
### Comportamiento
El clic activa el paso (violeta intenso) y lo hace sonar; el paso actual lleva borde blanco. En Velocidad/Valor cada paso muestra su número y una línea a la altura del valor. El pasaje de la ventana Pistas se redibuja al instante. Los cuartos de compás se separan con un hueco.

## Editores de listas (D)
Panel derecho con Evento · Marcador · Tempo · Compás. Al abrirlo se estrecha el área de Pistas y se ocultan controles de la barra.
- **Evento**: filtros (Notas, Cambio progr., Inflexión tono, Controlador, Aftertouch, Aftertouch polif., SysEx: azules; Inform. adicional) · + con tipo (Notas ✓, Cambio progr., Inflexión tono, Controlador, Aftertouch, Aftertouch polif., SysEx, Metaeventos, Fader, Fader MIDI) · Cuantizar No · Q · columnas L, M, Posición, Estado, C., Núm., Val., Longitud/Info · pie con nombre del pasaje y número de eventos
  - Edición: como el piano roll, más Borrar y trasladar
  - Funciones: Silenciamiento de notas ⌃M · Cuantizar eventos Q · Descuantizar ⌥⌘Q · Eventos de nota ▸ · Transformación MIDI ▸ · Bloquear / Desbloquear SMPTE
  - Visualización: Enlace ▸ · Posición relativa ⌃⇧R · Posición y longitud del evento como tiempo ⌃⌥R · Longitud como posición absoluta ⌃⇧A · SysEx en formato Hex · columnas (Bloqueado, Silenciado, Posición, Estado, Canal, Número, Valor, Articulación ⌃⇧D apagada, Longitud/Info)
- **Marcador**: Edición, Opciones, Visualización · + · Conjunto de marcadores Sin título ▾ · L, Posición, Nombre de marcador, Longitud · botón de texto
- **Tempo**: Edición, Opciones · Inform. adicional · Conjunto de tempo ▾ · Posición, Tempo (120,0000), Posición SMPTE (01:00:00:00.00)
- **Compás**: Edición · + Tmp. ▾ · Conj. compases ▾ · Posición, Tipo, Valor (Tmp. 4/4, Ton. Do mayor)

## Transformación MIDI (⌘9)
- Preajustes ▾ · Modo: Aplicar operaciones a eventos seleccionados ✓ · Aplicar operaciones y eliminar eventos no seleccionados · Eliminar eventos seleccionados · Copiar eventos seleccionados y, a continuación, aplicar operaciones
- Dos tablas con columnas Posición, Estado, Canal, Tono, Velocidad, Longitud, Subposición: condiciones (Todo / =) y operaciones, unidas por líneas azules en los parámetros sin cambio
- Operaciones: Inalterado · Corregir · Añadir · Inferior · Mín. · Máx. · Volteo · Mul · Div · Escala · Intervalo · Aleatorio · ±Aleat. · Invertir · Cuantizar · QuaMin · Expon. · Cresc. · Cres. rel. · Usar asociación
- Menú ⋯: Ocultar parámetros no utilizados ✓ · Posición relativa · Posición absoluta ✓ · La selección de marquesina define el intervalo de posición · La selección define el intervalo de posición o de tonos
- Botones: Solo seleccionar · Solo aplicar · Seleccionar y aplicar

## Editor de pasos (Ventana ▸ Abrir editor de pasos)
Menús Líneas, Edición, Funciones, Visualización y herramientas. Cada tono es una línea con barras verticales. Inspector: pasaje · Conjunto de líneas Automático · Línea (Parrilla Semicorchea, Grosor de lápiz 6, Estilo Sin marcos, Retardo, Longitud, Estado Control, Canal MIDI, Número 7, Articulación).

## Teclados y ventanas flotantes
- **Teclado**: piano de C2 a C6 con minimapa y ‹ ›; botón para pasar a Escritura musical
- **Escritura musical ⌘K**: Inflexión 1/2 · Modulación 3–8 · notas A S D F G H J K L Ñ { y W E T Y U O P · Sostenido (Tabulador) · Octava Z/X (C2) · Velocidad C/V (98). Las letras siguen la distribución del teclado español
- **Introducción por pasos ⌥⌘K**: acorde · redonda a semigarrapatea · puntillo, tresillo · silencio · ppp a fff (mf ✓) · Q · Canal 1 · teclado C0–C7 con franja azul de octava
- **Eventos flotante ⌥E**: una línea editable con el evento seleccionado
