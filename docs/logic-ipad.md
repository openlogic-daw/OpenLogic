# Logic Pro para iPad: lo observado

Visto en vivo el 25-12-2026 por duplicado de pantalla (ventana de 1203 x 867). Capturas en `referencias/logic-ipad/`.
Es la versión de iPad: sirve para el comportamiento; las medidas y los colores siguen saliendo de Logic 13.
La interfaz está en español en el iPad; en OpenLogic se mantiene el inglés.

## Piano Roll (`01`)
- Se abre debajo de las pistas y conserva la pista elegida arriba, a la vista. El botón del lápiz de la barra inferior queda encendido.
- Tiene su propia barra: notas o automatización, selección múltiple, Trim, lápiz, pincel, velocidad, copiar y Snap. Su Snap (semicorchea) es distinto del de las pistas (negra).
- Regla propia y, debajo, una franja con el nombre y el largo de la región.
- **Se abre aunque la pista no tenga regiones (`58`):** cuadrícula vacía desde el compás 1, teclado y herramientas activas. En OpenLogic solo aparece con una región MIDI, y por eso el usuario no supo abrirlo.
- Al abrirlo, la zona de pistas se encoge y se desplaza hasta la pista elegida; sus botones de región y automatización se atenúan.
- **Dibujar en una pista vacía crea la región sola (`59`, `60`):** toma el nombre de la pista y crece hasta el final del compás de la última nota. No se vio el instante de la primera nota.
- La nota recién dibujada queda elegida, en verde muy claro; las demás, verde normal. La última tecla usada queda azul.
- La nota dibujada sale muy corta (mucho menos que el Snap de corchea). En un piano con el pincel también salió muy corta (`88`), así que no depende de la batería.
- El Piano Roll sigue a la pista elegida: al pasar a otra sin regiones queda vacío, con el mismo cabezal.
- La región creada al dibujar ocupa solo el compás de la nota, no desde el compás 1 (`88`).
- **El Snap sigue al zoom:** compás con todo alejado (`36`), blanca (`34`), corchea (`35`) y semicorchea más cerca (`01`).
- Menú del Snap (`95`): Snap to Grid y Automatic, ambos marcados, y debajo Normal, tresillos pequeños o todos los tresillos. El cambio con el zoom viene de Automatic. Traducción mía.
- Con el Snap apagado, el control muestra Off (`97`).
- Menú `···` del editor (`97`): mostrar etiquetas de notas, color de nota (submenú) y seguir el cabezal al reproducir (submenú).
- En los menús, los títulos de grupo son grises y más pequeños, con una línea fina entre grupos. La opción bajo el dedo lleva una pastilla gris clara redondeada, casi del ancho del menú (`96`), y el control que lo abrió queda atenuado.
- El zoom horizontal y el vertical son independientes (`35`, `36`): cambia el ancho de los compases sin cambiar el alto de las filas.
- Notas sin elegir en verde, con la franja de arriba más oscura. Fuera de la región el fondo es más oscuro, y un marco verde fino la rodea (`36`).
- Al reproducir, la tecla que suena se oscurece en el teclado lateral. El cabezal del editor va aparte del de las pistas: cada área tiene su propia vista. En el editor el cabezal se fija a un tercio del ancho (33 %, `63`), igual que en las pistas. En `35` y `37` estaba al 47 %, justo después de hacer zoom; parece que el zoom lo descoloca.
- Al arrastrar el cabezal sale la burbuja con compás y tiempo (`61`). Al soltar se desvanece: el fondo se va antes que el número (`62`). El cabezal no avanza mientras se sujeta, aunque el botón de reproducir siga en verde.
- El teclado marca en azul la tecla de la nota usada. Etiquetas solo en los Do.

## Solo (`01` frente a `02`)
- Con un Solo activo se tiñen de amarillo los números del LCD, el cabezal, el título de la región en Solo y el botón S general de la cabecera.
- Sin Solo, los números del LCD vuelven a azul claro y el cabezal a blanco.

## Inspector de región (`01`, `03`)
- Secciones plegables: General, Quantize y Details.
- Quantize: valor, Q-Swing, Q-Strength, Q-Range, Q-Flam, Q-Velocity, Q-Length y algoritmo (Classic).
- Con Quantize en Off, los valores salen atenuados (`64`).
- Menú de Quantize (`65`): Off, 1/1, 1/2, 1/4, 1/8, 1/16, 1/32, 1/64 y los tresillos desde 1/2; sigue más abajo. Marca de verificación a la izquierda del valor actual, sin iconos.
- El título dice de qué es el inspector y tiene selector (región, nota); debajo, el nombre o el número de elegidos. A la derecha, un alfiler para fijarlo.

- Al borrar todas las notas, la región queda vacía con su tamaño (`75`); no desaparece sola.
- Sin notas en la región se atenúa también el menú Selection.

## Mover una nota (`73`, `74`)
- En su sitio original queda una sombra gris hasta soltar.
- Línea guía vertical fina en el inicio de la nota, desde la regla hasta abajo.
- El LCD muestra solo la posición, en azul (`6 2 3 1`), igual que al arrastrar un patch.
- El inspector sigue con la posición antigua hasta soltar.
- La tecla de destino se marca en azul (azul oscuro si es negra), y el medidor de la pista se mueve: parece que la nota suena al pasar.
- Al llevarla hacia un borde, la vista se desplaza en vertical (`74`).
- Se movió con el lápiz activo, sin cambiar de herramienta.

## Herramientas del Piano Roll (`88`, `90`, `91`)
- Trim, Pencil, Brush y Velocity; solo la elegida enseña su nombre.
- Con Trim, la nota elegida lleva dibujadas dentro dos asas finas, una a cada lado (`90`).
- Con Velocity, cada nota lleva una raya horizontal (`91`). Puede indicar la velocidad por su altura, y la franja oscura de arriba de las notas también; sin confirmar.
- Elegir una nota de otra región no cambia la región activa: la primera sigue con el título claro.

## Automatización en el editor (`89`)
- Se entra con el segundo botón de la izquierda. Sustituye el teclado y la rejilla de notas; las notas quedan como rayitas tenues de fondo.
- Barra propia: modo (Read, en verde), Parameter (Volume), selección, mover, Pencil, Brush, curva y un botón más sin identificar.
- El fondo de la región se tiñe de verde oscuro y el valor actual es una línea horizontal fina.

## Automatización en las pistas (`99` a `101`)
- El botón de la línea con puntos la enciende para todas las pistas a la vez. Las cabeceras se ensanchan (de 447 a 565 px en la captura) y las pistas crecen (de 81 a 126 px).
- Cada cabecera gana el modo (Read, en verde) antes de M S R, y una segunda fila con el parámetro (Volume) y su valor (`+0,0 dB`), los dos en amarillo.
- Las regiones pasan a verde oscuro translúcido; solo el título queda en verde pleno. Las notas casi no se ven.
- Sin puntos, el valor es una línea gris fina de lado a lado, también fuera de las regiones. Al mover el fader bajan juntos la línea y el valor (`100`).
- **Con puntos (`102`):** línea y puntos amarillos, con relleno amarillo muy tenue por debajo hasta el fondo de la pista. El botón Read de esa pista pasa a verde lleno con texto blanco; sin puntos solo tiene el texto verde.
- Tras el último punto, la línea sigue recta con su valor.
- **Arrastrar un punto (`103`, `104`):** el punto y sus dos tramos vecinos se ponen blancos. Encima sale un globo oscuro con el valor (`-∞ dB`, `+3,4 dB`), aparece una línea guía vertical que cruza toda la zona de pistas y el LCD muestra solo la posición, en azul.
- El fader y el valor de la cabecera no cambian mientras se arrastra un punto lejos del cabezal: muestran el valor en el cabezal.
- Al soltar, el punto recién tocado y sus tramos siguen blancos (seleccionado), también al reproducir (`105`).
- Al reproducir, el fader y el valor de la cabecera siguen la línea: `-2,9 dB` en 1.1 y `-6,8 dB` en 1.4 (`105`, `106`).
- La automatización es de la pista: se borraron las regiones y el fader siguió moviéndose solo, también al grabar y fuera de la vista de automatización (`110`, `111`).
- La herramienta de mover se llama "Trasladar" en español (nombre inglés por confirmar). Con ella el último botón es el de copiar; con Pencil es otro, en forma de ángulo con dos puntos (`112`, `113`).
- Las notas grabadas se ven detrás de la línea en verde apagado (`112`).
- Se pueden crear puntos mientras suena (`115`). Tras hacerlo, la vista dejó de seguir al cabezal, que siguió hasta salirse por la derecha; al parar tampoco volvió a él.
- Con `-∞ dB` el fader queda pegado a la izquierda (`115`).
- Las herramientas de regiones cambian por las de automatización: mover, Pencil, Brush, curva y otra sin identificar.
- Con las pistas más altas, los controles se quedan arriba y no se estiran (`101`).

## Ciclo (`92` a `94`)
- Zona de ciclo en la mitad de arriba de la regla, igual en las pistas y en el Piano Roll. Apagada, gris (`#202125`, contra `#0d0e10` fuera de ella); encendida, amarilla (`#dfad00`) con los números en negro.
- El botón encendido es de un amarillo más oscuro (`#b89409`) con el icono blanco. Medido en la imagen duplicada, puede variar algo respecto al iPad.
- En un proyecto nuevo la zona va del compás 1 al 5.
- Encender el ciclo no cambia el color de las regiones ni mueve el cabezal, que puede estar dentro de la zona (`98`).

## Inspector de pista (`76`)
- Sale cuando no hay región ni nota elegida. El orden de niveles es pista, región y nota, y la flecha de arriba a la izquierda sube uno; en pista está atenuada.
- General: Name, Color (casilla rellena), Icon, tipo de región por defecto (MIDI), MIDI In Port, MIDI In Channel, MIDI Out Channel y Delay en ms. Debajo, More plegado. Traducción mía; comprobar los nombres.

## Selección de notas (`66`, `67`)
- Select sustituye toda la barra del editor: Selection y Functions como menús, y cortar, copiar, pegar (atenuado si no hay nada) y borrar.
- El recuadro es gris translúcido con borde fino claro. Las notas pasan a verde muy claro mientras se arrastra, y el inspector cuenta en vivo.
- Una nota ya elegida se quitó al entrar en el recuadro: parece que invierte la selección (visto una vez).
- En la franja de la región, una barra gris marca de la primera a la última nota elegida.
- **Inspector de nota:** Time Quantize (algoritmo, valor, Q-Swing, Q-Strength y un enlace azul para repetir), Scale Quantize (tónica, escala y enlace) y Details (Mute, posición y más abajo sin ver).
- El Quantize de las notas usa el mismo menú que el de la región (`68`). La barra de desplazamiento del menú solo sale al abrirlo o moverlo.
- Con Quantize activo, los valores se aclaran y cada uno tiene su casilla (`69`); en Off, sin casilla y atenuados (`64`).
- Sin notas elegidas, el inspector vuelve a la región y se atenúan Functions, cortar, copiar y borrar; pegar queda activo si hay algo copiado (`69`).
- **Menú a media animación (`71`):** el panel está encogido y casi transparente, pegado al valor de donde salió (esquina superior derecha), con el texto encogido también. El valor nuevo ya se lee debajo. Por el valor cambiado parece el cierre; duración sin medir.
- **Quantize se aplica al elegir el valor, sin botón de confirmar (`79` antes, `80` después):** las 37 notas pasaron a la blanca más cercana y quedaron apiladas; el inspector sigue contando 37 y la miniatura de la región cambia a la vez.
- **Quantize no destruye la posición original (`80`, `81`, `82`):** tras pasar por blanca y redonda, con las notas apiladas, elegir corchea las volvió a repartir. OpenLogic debe hacer lo mismo.
- El resultado se ve mientras el menú todavía se está cerrando (`81`), lo que confirma que `71` era el cierre: encoge hacia el valor y se desvanece.
- **Arrastrar un número del inspector (Q-Swing, `83`, `85`):** el LCD muestra solo el valor nuevo, más blanco, y el cambio desde donde empezó, en azul: `23 -27` (venía de 50), `5 -84` (venía de 89).
- Las notas se mueven en vivo al cambiar el swing: solo las pares de la rejilla. Con 50 van rectas; con 89 casi tocan la siguiente (`84`), y con 5 casi se pegan a la anterior.
- **Q-Strength (`86`, `87`):** con 0 % las notas vuelven a donde se tocaron, aunque Quantize siga en 1/4; con 90 % quedan casi en la rejilla. También en vivo y con el mismo LCD (`0 -100`, `90 -10`).
- Con varias notas distintas, la posición muestra un `*` en cada casilla.
- Con todas las notas elegidas (`70`), el inspector pone "9 selected" (traducción mía), la tecla usada queda azul y pegar sigue atenuado.
- Notas dibujadas seguidas con Snap en corchea (`72`): caen en su rejilla y solo la última queda elegida.

## Regiones (`03`)
- Miniatura de la región MIDI (`30`): cada nota es una raya clara fina a su altura y con su largo, sobre el verde pleno. La región sin elegir lleva el título en el mismo verde que el cuerpo; elegida, en verde claro (`98` y `30`).
- Los nombres que no caben se recortan por el medio (`Del…ssic`, `98`).
- Elegida: título verde claro con letra oscura, y asas blancas anchas a los lados para recortar.
- La región de la pista 1 lleva a la izquierda una flecha y un número con selector (`3`), y un icono de capas en el nombre. Parece una carpeta de tomas; sin confirmar.

## Paneles
- Tira de canal (`04`): columna estrecha entre el inspector y las pistas, con S, M, Pan, fader y nombre con número de pista.
- Browser (`05`, a mitad de la animación): empuja el área de pistas en horizontal; su contenido está oscurecido en ese momento. No se sabe si la captura es al abrir o al cerrar, ni cuánto dura.
- Browser, inspector y tira de canal se manejan desde la izquierda de la barra inferior; editor, Smart Controls y Mixer desde el centro; el teclado, a la derecha.

## Reproducción (`06`, `07`)
- Play se pone verde y el botón de ir al inicio pasa a ser Stop.
- El cabezal queda fijo en pantalla (x = 698 en ambas capturas) y se desplaza el contenido. Está a un tercio del área de pistas, no en el centro. Con el Browser abierto el área es menor y sigue a un tercio (`18`).
- Al arrastrar el cabezal (`21`) sale un globo con compás y tiempo (`62.1`). En las dos capturas del arrastre cae en un compás exacto. La vista pasó del compás 11 al 56 con el cabezal junto al borde derecho, así que parece desplazarse sola.

## Superficies para tocar (`08`, `10`)
- El botón del teclado abre un panel de casi media pantalla. La barra de paneles sube y queda entre las pistas y el panel.
- La superficie depende del instrumento de la pista: pads para House Heads, teclado para Classic Slap House Bass.
- Pads: rejilla de 6 x 2, cada uno con nota y nombre arriba, icono y nombre. Color por familia: platos en cian, bombo en magenta, caja, rim y clap en naranja, congas en verde. El número de la esquina (`1`) solo está en Closed y Open HiHat; parece el grupo de exclusión.
- Teclado: cambio de octava, Sustain con bloqueo, Scale y tres modos (Play y otros dos). Etiquetas solo en los Do; la tecla pulsada se oscurece.
- A pantalla completa el teclado pasa a dos filas; la de arriba empieza dos octavas más aguda (`17`).
- Al tocar se enciende `In` en azul en el LCD, y el nivel sale como dos barras verdes dentro del fader de la cabecera, con la punta amarilla cuando sube. Al bajar, la marca del pico se queda arriba mientras la barra cae (`24`).

## Browser de patches (`09`, `10`)
- Filtros por etiquetas de color: la elegida queda rellena con una X, y las relacionadas siguen en otra fila. Hay Clear All, buscador y filtro.
- Escucha previa: el icono de la fila pasa a pausa mientras suena. Abajo hay volumen de escucha.
- Bajo la última pista, con el Browser abierto, dice que se arrastre ahí para crear pistas de instrumento.
- Tras elegir Classic Slap House Bass apareció la pista 54, elegida y con R en rojo; la 28 perdió el rojo. No se vio con qué gesto se creó.
- El patch cargado en la pista elegida lleva un punto blanco a la izquierda.

## Mixer (`11`, `14`)
- Se abre bajo las pistas y convive con Browser y teclado. Al faltar altura, las pistas quedan en una sola fila compacta con la pista elegida, y las tiras recortan sus huecos.
- Barra propia: selección múltiple, añadir, Mix y encendido de plugins. Debajo, una tira con el número de cada canal para desplazarse, con filtro.
- Nombre y número abajo, sobre el color del canal: verde los instrumentos, magenta Stereo Out, morado Master. Las pistas de Drum Machine Designer llevan una flecha para desplegar.
- Stereo Out se repite fijo a la derecha.
- **El LCD muestra el valor mientras se mueve un fader** (`40`, `41`): desaparece todo lo demás y queda solo `-40,0 dB`, centrado y con cifras muy espaciadas. El fader de la cabecera de la pista se mueve a la vez.
- Tira a más altura: volumen y pico en dos casillas (pico en verde), escala del fader a la izquierda, escala del medidor de 0 a 60 a la derecha y dos barras verdes finas con marca de pico. El 0 del fader es una raya blanca más larga. Master no lleva medidor.
- La tira de números lleva un medidor diminuto por canal (`39`).
- **Piano Roll y Mixer se ven a la vez**, uno sobre otro (`38`); en OpenLogic se sustituyen.
- Hueco de instrumento en verde, de efecto en azul. El plugin abierto lleva borde blanco. El E-Piano se ve apagado; no se sabe el motivo.

## Plugins (`12` a `16`)
- Se abren dentro de la ventana, entre las pistas y el Mixer, no en una ventana flotante. Cabecera: cerrar, encendido, nombre, ajuste, Automation (Read en verde) y más opciones.
- Vista de la cadena (`13`): pestañas Track, Sends y Output; efectos MIDI a la izquierda del instrumento y de audio a la derecha. Alchemy muestra ahí sus ocho variaciones en 4 x 2.

### Channel EQ
- Un punto por banda, de color propio: amarillo, naranja, cian y morado, de grave a agudo en la posición inicial.
- Al arrastrar, el punto crece y brilla con el color de la banda, se ilumina una franja vertical con su rango y sale una línea horizontal a la altura del punto. Los demás puntos quedan apagados.
- La línea y el relleno de la banda activa toman su color; las demás siguen rellenas en azul grisáceo.
- En vertical cambia la ganancia y en horizontal la frecuencia, en un solo gesto. La curva se corta en el borde superior.
- Escala de 15 a -15 dB y de 20 a 20k Hz; Gain general a la derecha.

## Menú de pista (`19`)
- Título con el nombre de la pista en gris. Grupos separados por líneas:
  1. Name, Color & Icon (con submenú), Duplicate, Duplicate with Content
  2. Create Summing Stack, Create Folder Stack
  3. Show Patches, Find Similar, Save Patch
  4. Delete, Delete Unused Tracks, en rojo
- Los nombres en inglés son traducción mía del español: hay que comprobarlos antes de usarlos.
- Vidrio oscuro con esquinas muy redondeadas: el icono verde de detrás se ve muy difuminado.

## Menú de región (`31` a `33`)
- Nombre de la región, luego Cut, Copy y Delete como iconos en fila (Delete en rojo) y debajo una lista en la que todo son submenús.
- Orden: Edit, Select, Cycle, Takes and Folders, Name and Color, Move, Trim, Split, Chords, Bounce/Join, Convert. Traducción mía; comprobar los nombres.
- Si no cabe, se desplaza, con una barra fina a la derecha y rebote al pasarse; en los bordes el texto se funde con el vidrio.
- El verde de la región se cuela por el borde superior del vidrio y tiñe la parte alta del menú.
- Con el menú abierto la reproducción sigue, pero la vista deja de desplazarse y el cabezal sale por la derecha.

## Sin pistas (`20`)
- Se apagan duplicar pista y todos los botones de paneles salvo el Browser.
- Del cabezal solo queda la marca en la regla, sin línea, y desaparecen las líneas de compás. La reproducción sigue.

## Crear pista (`22`, `23`)
- Título centrado y, con el proyecto vacío, Close Project a la izquierda. No hay botones Cancel ni Create.
- Cuatro tarjetas en 2 x 2: MIDI (verde), Audio (azul), Pattern (morado) y Session Player (amarillo, con selector Drummer). Cada una con su tipo debajo y un botón de opciones.
- Debajo, número de pistas y una fila Patches, Loops, Samples.
- El velo oscurece todo lo demás y la ventana queda nítida por encima.
- Después apareció una pista MIDI con el instrumento Deluxe Classic, elegida y con R en rojo, con Browser y teclado a la vista. No se vio qué tarjeta se tocó.

## Grabación (`25` a `27`)
- Se ponen rojos: el fondo del LCD con sus números en rosa, `In`, el cabezal y su línea, y los botones R y Record rellenos. Play sigue en verde.
- La región se dibuja en rojo oscuro desde donde empezó hasta el cabezal, con el nombre de la pista y un punto blanco a la derecha.
- Las notas aparecen en vivo, en rosa claro.
- El cabezal avanza hasta un tercio del área y desde ahí se queda fijo, como al reproducir.
- El Browser cambia su contenido por "Recording in progress" (en español, "Grabación en curso"; el texto inglés está sin comprobar).
- Se apagan volver atrás, el nombre del proyecto y duplicar pista. El teclado, el cambio de octava y los paneles siguen activos.
- El metrónomo se puede encender y apagar sin parar la grabación.
- Al detener (`29`): la región pasa a verde y queda elegida, y vuelven el Browser y los botones apagados. La región termina en el compás 43 aunque el cabezal se paró en el 44; falta saber con qué regla se recorta.

## Botón del metrónomo (`28`; el usuario pidió expresamente no olvidarlo)
- **Apagado:** fondo gris oscuro y dibujo gris. **Encendido:** fondo morado y dibujo blanco, igual que `1234`.
- **Encendido y en marcha, se anima en cada golpe:**
  1. En el golpe, el cuerpo del metrónomo se rellena de blanco.
  2. El relleno se desvanece hasta quedar solo el contorno.
  3. A la vez, la aguja pasa al otro lado con un fundido: durante un momento se ven las dos, izquierda y derecha. No gira.
  4. Se queda en ese lado hasta el siguiente golpe.
- Sin tiempos medidos: la ráfaga no guarda la hora de cada fotograma.
- Al encender o apagar no se captó ningún paso intermedio; puede ser instantáneo o demasiado rápido para la ráfaga.

## Compases
- **Reproducir o grabar:** el cabezal avanza hasta un tercio del área visible y se queda fijo; la regla, las líneas de compás y las regiones se desplazan debajo (`06`, `07`, `18`, `26`, `27`).
- **Arrastrar el cabezal:** globo encima con compás y tiempo (`62.1`), que tapa la regla. El LCD marca la misma posición a la vez (`21`).
- **Regla:** número a la derecha de la línea de cada compás y marcas menores para los tiempos; la línea del compás baja por las pistas.
- **LCD:** compás, tiempo, división y tick (`7 4 1 175`), con los ceros sobrantes casi invisibles; al lado, tempo, 4/4 y tonalidad.
- **Cuenta previa:** botón `1234`, encendido en morado. Durante la cuenta no hay captura, así que falta ver qué muestran el LCD y el cabezal.

## Live Loops (`42` a `47`)
- Se cambia entre cuadrícula y pistas con los dos primeros botones. Las cabeceras de pista son las mismas; las celdas sustituyen a la línea de tiempo.
- Barra propia: selección múltiple y modos Play, reproducir desde (sin confirmar), Record y lápiz. El elegido muestra su nombre; Record se pone rojo.
- Arriba a la derecha, Quantize Start (1 compás), con un reloj pequeño que se llena y vuelve a empezar durante la reproducción.
- Abajo, las escenas numeradas con una flecha para lanzarlas y un botón cuadrado para parar todo. Cada fila tiene a la derecha su propio control: cuadrado cuando algo suena o graba en ella.
- Celda vacía: rectángulo apenas más claro que el fondo; verdosa en la batería desplegada. En modo Record lleva un punto gris en el centro.
- **Celda grabando (`45`, `46`):** título rosa, fondo rojo oscuro y un círculo rojo que se llena en sentido horario. LCD y R en rojo, igual que al grabar en pistas.
- **Celda con contenido:** título y borde del color de la pista (verde, magenta) y fondo oscuro. En modo Record, punto blanco.
- **Celda sonando (`47`):** el mismo círculo en gris, que se llena en sentido horario.
- Celda elegida: borde blanco.
- Drum Machine Designer desplegado (`44`): una subpista por pieza, sangrada, con su icono de color.

### Pistas y cuadrícula a la vez (`48`, `51`)
- Tras usar Live Loops, en las pistas sale una columna entre cabeceras y regiones con un `◀▷` por pista, que parece decidir si suena la cuadrícula o la línea de tiempo.
- Con la flecha izquierda rellena, la región recién grabada sale **gris**, y el usuario confirmó que **no sonaba**. No se vio el cambio de vuelta a pistas.
- Es confuso: el usuario no entendió por qué no sonaba. En OpenLogic conviene avisarlo mejor.

## Batería y tempo (`49`, `50`)
- Pad pulsado: resplandor de su propio color desde el centro.
- Según el kit, la esquina del pad muestra solo la nota (`49`) o nota y nombre, `C1 - Kick 1` (`78`). Un `1` a la derecha en los hi-hats: probablemente el grupo de exclusión.
- Al empezar a grabar aún no hay región (`77`); aparece después, al parecer con la primera nota.
- Sin nada elegido y grabando, el inspector muestra Region Defaults (`77`), los valores que tomarán las regiones nuevas.
- El indicador MIDI `In` del LCD se enciende azul en reposo y rojo al grabar.
- Cada golpe es un punto en la región; la altura de las filas se reajusta según las notas visibles.
- Al parar se recortó también el principio: la región empezaba en el compás 1 mientras se grababa y quedó en el 2, donde estaba la primera nota.
- El tempo cambió varias veces (127, 162, 87, 91) sin verse ninguna ventana; no se captó el gesto.

## Arrastrar un patch (`43`)
- Al llevarlo a la zona vacía, recuadro azul con el tamaño de la pista futura, icono bajo el dedo con un `+` verde, y toda la barra de control sustituida por un texto: "Create new track with patch" (traducción mía).
- Sobre una pista que ya existe, el texto pasa a "Replace with patch" (traducción mía) con un fundido entre los dos textos (`56`).
- Sobre la línea de tiempo no se puede soltar (`55`): símbolo de prohibido en el icono y en la fila, línea guía amarilla ajustada al compás y el LCD solo con la posición, en azul.
- Al soltarlo, la pista nueva queda elegida y armada, y la anterior se desarma (`57`).
- Escuchar antes de cargar (`54`): en la fila elegida el icono pasa a ▶, y a pausa mientras suena. No cambia la pista.
- Un punto blanco a la izquierda marca el patch que usa la pista elegida (`57`).
- La columna de cabeceras se ensancha si alguna pista necesita la flecha de desplegar.

## Proyecto nuevo (`52`)
- Pantalla completa, Cancel en azul arriba a la izquierda y título grande.
- New Empty Project: dos tarjetas anchas, Tracks y Live Loops, con icono blanco y un `+` azul; a la derecha, enlace a los ajustes del proyecto nuevo.
- Debajo, filas que se desplazan en horizontal: lecciones, paquetes de sonidos (con aviso de instalado) y cuadrículas de Live Loops. Línea fina entre secciones.

- **Al crearlo (`53`), en las capturas no aparece ningún diálogo de pista:** se abre con una pista de instrumento (Deluxe Classic), armada, el Browser de patches y el teclado abiertos. 120 BPM, 4/4, Do mayor, cuenta previa y metrónomo encendidos. No se vio el instante intermedio.
- El sombreado de la regla hasta el compás 5 es la zona de ciclo apagada (ver Ciclo).

## Grabar con el teclado en pantalla (`107` a `109`)
- El teclado ocupa la mitad de abajo y la barra de paneles sube encima de él. Tiene barra propia: tipo de teclado, octava (`< 0 >`), Sustain con candado, Play, otro modo sin identificar y Scale.
- Las teclas pulsadas se oscurecen a gris, sin animación visible en las capturas.
- Al grabar se ponen en rojo el LCD, el cabezal, la R y la región, con las notas en rosa claro según se tocan. Se atenúan el nombre del proyecto, volver y duplicar pista (`108`).
- Al reproducir, el teclado marca también las notas de la región que suenan, igual que las pulsadas (`114`).
- La tecla negra pulsada se oscurece casi a negro y pierde el borde inferior claro (`111`).
- Grabando, el cabezal queda fijo a un tercio de la zona de pistas y todo se desplaza debajo (`110`, `111`).
- Con el ciclo encendido, al parar quedaron dos regiones seguidas, compases 1-3 y 3-5; la primera, seleccionada (`109`). No vi por qué se partió ahí.

## Seguir el cabezal (`116`, `117`)
- Pistas y Piano Roll lo siguen por separado: en `117` el Piano Roll va por el compás 25, con el cabezal a un tercio, y las pistas siguen quietas en el 1.
- Cuando las pistas no siguen, el cabezal sale por la derecha y la vista no salta de página (`116`).
- La reproducción no se para al acabar la última región.

- Tras abrir el menú `···` del Piano Roll, donde está seguir el cabezal, este también dejó de seguirlo: la vista se queda quieta y el cabezal avanza (`118`).
- `119` es la mejor referencia del Piano Roll: notas largas sin seleccionar, verde pleno con borde oscuro fino y esquinas casi rectas, título de la región claro y zona anterior al compás 1 en negro.

## Límites del Piano Roll (`120`)
- La nota más grave es C-2 (en español, Do-2). Al desplazarse más allá, teclado, rejilla y región terminan ahí, con esquinas redondeadas, y debajo queda un hueco negro. Parece el rebote del iPad; no vi la vuelta.
- Las barras de desplazamiento son finas, grises y solo se ven al moverse; la vertical se encoge en el tope.

- Por arriba pasa lo mismo, pero el título de la región sigue pegado a la regla y el hueco negro queda entre él y las teclas (`121`).

## Navegador de patches de instrumento (`122`, `123`)
- Panel de la izquierda: volver, título, búsqueda y filtros; debajo, dos filas de etiquetas que se desplazan de lado. Color según el tipo: morado para instrumentos y carácter, naranja para género (Hip Hop), azul para ánimo (Agresivo).
- Una etiqueta elegida pasa a pastilla llena con una × para quitarla, aparece un botón para borrar todos los filtros y las demás etiquetas se reducen a las que aplican (`123`). La del paquete Ultimate 808s es azul violeta.
- Cada patch lleva una nota musical verde; el elegido la cambia por un triángulo gris de reproducir y se resalta la fila. Abajo: un botón sin identificar, volumen de la escucha y `···`.

## Menú general (`123`)
- El `···` de arriba a la derecha: Settings, recuperar MIDI (lo tocado sin grabar) y personalizar la barra de control.

## Ajustes (`124` a `126`)
- Ventana centrada, gris oscuro y esquinas redondeadas, con el fondo oscurecido por igual y visible detrás. Se cierra con una × redonda arriba a la derecha.
- Arriba, dos pestañas: ajustes de la app y del proyecto. A la izquierda, General, Audio, Recording, MIDI, Automation y View, con la elegida en gris más claro; a la derecha, tarjetas grises con una explicación pequeña debajo.
- **Audio:** selección automática de dispositivos (interruptor azul), entrada, salida, orientación del micrófono, búfer (256 samples) y ganancia de entrada. El nombre de la salida está tapado en la captura.
- **Recording:** WAVE (BWF) y 24 bits. Al grabar MIDI encima de otra región: con ciclo, fusionar; sin ciclo, crear carpeta de tomas.
- **Automation:** mover la automatización de pista con las regiones: preguntar.

- **Del proyecto (`127`):** General, Audio, Recording, Flex, Synchronization, Metronome y Tuning. En General, cargar solo los plug-ins necesarios para reproducir el proyecto (activado).
- La ventana se mueve en vertical: en `127` está desplazada hacia abajo y el fondo, menos oscuro que en `124`. El velo cambia a la vez que la ventana.
- Menú `?` (`128`): lecciones, ayuda, novedades, soporte y enviar comentarios. La ayuda abre el navegador.

## Editar tocando el LCD (`129` a `131`)
- Cada parte del LCD abre su propia ventanita debajo, sin oscurecer el fondo, con título centrado y OK en azul.
- **Tempo (`130`):** dos modos, rueda y número (`#`); valor en azul sobre pastilla azul oscura, botones ▼ ▲, rueda giratoria con marcas y Tap Tempo. El LCD ya muestra el valor nuevo con la ventana abierta.
- Con la rueda el tempo cambia en vivo, con valores enteros en lo visto (148, 130, 78). Con el teclado (`132`) lo escrito, `65`, no pasa al LCD, que sigue en `78,0`. Al volver a la rueda ya estaba aplicado (`133`); no vi con qué gesto se confirmó.
- **Animación del selector de dos opciones (`133`):** la pastilla gris se desliza de una a la otra; en la captura va por el camino, a unos 19 px de su sitio, y el contenido de abajo ya es el nuevo. Duración sin medir.
- Lo mismo entre mayor y menor (`135`, `136`): la pastilla va por la mitad y el LCD ya muestra la tonalidad nueva. El cambio es inmediato y la animación solo lo acompaña. La pastilla conserva su ancho y los textos no se mueven.
- El ▼ o ▲ pulsado se pone gris mientras se toca (`134`).
- Al cambiar el tempo, la región MIDI ocupa los mismos compases.
- **Posición (`131`):** compás, tiempo, división y tic, cada uno con su etiqueta; el campo activo, en azul. ▼ ▲ y teclado numérico con borrar, siguiente campo e intro.
- **Compás y tonalidad (`129`):** numerador y denominador; mayor o menor; tonalidad.

## Pista de acordes (`130`, `131`)
- Con ella visible queda encendido el botón de la caja con flecha de la cabecera de pistas (`137`): parece el que muestra y oculta las pistas globales.
- Fila global bajo la regla, encima de las pistas: selector con el nombre, un botón + y el acorde (C, en español Do) en gris.

## Tijeras (`138`, `139`)
- Con Split elegida, la región seleccionada lleva una marca: etiqueta blanca con tijeras en su borde de arriba y línea blanca vertical que cruza la región y la regla. La marca se puede llevar a otro punto (compás 5 en `138`, algo después en `139`).
- Con Split, la región seleccionada no muestra las asas blancas de Trim.
- En el menú de región, Split abre un submenú: por el cabezal o por los localizadores. El submenú sale al lado, y la fila que lo abrió queda resaltada con una pastilla gris (`138`).
- Con el navegador abierto, la zona vacía bajo las pistas dice que se arrastre ahí para crear pistas de instrumento.

## Herramientas de región (`138` a `141`)
- Trim, Loop, Split y Stretch en un solo grupo: la elegida se ensancha para mostrar su nombre y las demás quedan en icono. Copy va aparte, puede estar encendido a la vez (`141`) y desaparece con Split.
- Con Loop, la región seleccionada solo tiene un borde blanco fino, sin asas (`140`).

## Pista de instrumento nueva (`141`)
- Aparece debajo, seleccionada y armada (R roja), y la que estaba armada deja de estarlo. Nombre provisional "Inst. 27", icono de nota musical negra sobre verde.
- Lleva el número 28 aunque solo se ven tres: la pista de batería, plegada, parece contar también sus pistas internas.

## Selector de icono de pista (`142`, `143`)
- Se abre desde Icon en el inspector de pista, pegado a esa fila con un piquito, sin oscurecer el fondo.
- A la izquierda, nueve categorías: batería, percusión, graves, guitarra, teclados, cuerdas, viento, efectos de sonido y otros. La elegida va en una pastilla gris.
- A la derecha, cuadrícula de seis por fila: arriba los planos en gris; tras una línea, los realistas a color.
- En la pista, el icono plano toma el color de la pista. En el inspector sale en blanco (`144`).
- Los dibujos son de Apple: para OpenLogic hacen falta iconos propios o libres.

## Proyecto nuevo con pista de audio (`145`)
- Se abre con una pista "Audio 1" azul, con icono de onda, seleccionada y armada. La cabecera es algo más estrecha que con instrumentos.
- El navegador pasa a patches de audio. Sin paquetes instalados muestra un aviso centrado y un botón para descargarlos.

## Logic en ventana pequeña (`146`)
- Al estrecharse quita cosas en vez de encogerlas: desaparecen el nombre del proyecto y el botón `1234`, el LCD se queda en compás y tiempo, y los selectores de vista se reducen a la opción activa. Los botones conservan su tamaño.

- Aún más estrecho (`153`): se van el ciclo, el metrónomo y deshacer; las herramientas pasan a un solo botón con menú, y la cabecera de pista se queda en nombre, icono y un punto, sin M S R ni fader.

## Menú de pista de audio (`152`)
- Título con el nombre completo en gris. Después, por grupos: nombre, color e icono (submenú), duplicar y duplicar con contenido; crear pila de suma o de carpeta; mostrar y guardar patch; y en rojo, eliminar y eliminar pistas sin usar.
- El vidrio deja ver desenfocado lo que hay detrás: sobre las teclas blancas el menú se aclara mucho.

## Arrastrar un audio desde fuera (`147`)
- Tras arrastrarlo desde Archivos, Logic pregunta con qué crear la pista: Sample Alchemy, Quick Sampler, Drum Machine Designer o cancelar. No vi en qué punto exacto se soltó.
- El aviso completo está en `148`, centrado en la ventana de Logic; Cancel va en negrita.
- Al elegir un instrumento crea una pista verde con el nombre del archivo recortado por el medio, icono de onda sobre teclas, y abre el teclado (`149`). No crea región. No vi cuál de los tres se eligió.
- Mientras lo prepara sale "Analizando…" con una barra fina azul y Cancel (`150`). La pista ya existe detrás con nombre provisional ("Inst. 2") y cambia de nombre e icono al acabar.
- Se toca con el teclado en pantalla (`151`).
- El aviso es una tarjeta gris con título en blanco y opciones en azul separadas por líneas; Logic se oscurece detrás.

## Región de audio (`154`)
- Al soltar el archivo en la zona de compases, sin preguntar nada, crea una pista de audio nueva con su nombre y la región en el compás donde se soltó (el 2).
- Recién creada y seleccionada: título en azul muy claro (`#cbe7fd`) con texto azul oscuro, cuerpo azul (`#346ead`), onda clara (`#d0e6fe`) centrada y borde claro fino. Icono de pista `#419efe`. Medido en la imagen duplicada.
- Llevada al compás 1, con Trim muestra las mismas asas blancas que una región MIDI (`155`). La reproducción seguía en marcha.
- En la región el nombre va entero; en la cabecera, recortado por el medio.
- A esta altura de pista se dibuja una sola onda, no una por canal.

## Mixer con pistas de audio (`156`)
- Color del nombre por tipo: audio `#346ead`, Stereo Out `#a31989`, Master `#6637ab`. El plug-in activo (Channel EQ) es un botón azul lleno `#006cd3`.
- Stereo Out sale en su sitio y repetido fijo a la derecha, ahí sin color. El Master no tiene paneo, solo, ni pico.
- El pico va en verde (`-9,1`) al lado del valor del fader, y su casilla queda vacía si la pista no suena.
- Arriba, una tira con un medidor pequeño por canal, para ver todos a la vez.
- Con el panel bajo, los canales se cortan por el fader y quedan siempre a la vista M, S y el nombre.

## Plug-ins en una pista de audio (`157` a `162`, `171`)
- El Mixer tiene dos vistas: Mix (paneo, fader) y Setup, con entrada, salida, efectos, envíos y grupo.
- Efectos y envíos van en marcos de borde azul con un `+`. Un plug-in puesto es un botón azul lleno con nombre corto (`Chan EQ`, `Tube EQ`); el apagado, gris (`Comp`). Debajo queda un `+` para el siguiente.
- El `+` abre una lista por categorías que se navega hacia dentro, con volver arriba a la izquierda (`157`): Audio FX, EQ, y ahí Channel, Linear Phase, Match, Single Band y la colección Vintage.
- Al añadirlo se vio abierta la zona de plug-ins encima del Mixer, con los dos botones de abajo encendidos (`158`). Tiene pestañas Track, Sends y Output, y la automatización a la derecha.
- Cada plug-in es una tarjeta de color (aquí verde azulado) con botón de encendido, nombre y sus controles principales; al lado, `+` para otro efecto.
- La perilla es negra con un arco del color de la tarjeta. Al moverla, su etiqueta (Drive) cambia por el valor (`4.2`), en el mismo sitio (`159`).
- **Cadena (`161`):** las tarjetas van de izquierda a derecha en el orden de los huecos del Mixer, de arriba abajo. Cada una mide lo que necesitan sus controles. El hueco lleva un nombre abreviado (`SmpleDly`).
- **Apagar (`160`, `162`):** el nombre se atenúa y el botón pasa de disco de color a icono blanco sin fondo; tarjeta y perillas conservan su color. A la vez, su hueco del Mixer pasa de azul a gris.
- **Seleccionado:** borde blanco redondeado en la tarjeta y en su hueco del Mixer a la vez, esté encendido o no.
- Colores de tarjeta: EQ `#21434c`; Bitcrusher y Sample Delay `#162635`. Parece ir por tipo de efecto.
- El valor que se ve al mover sale en el color de acento (`0.0 dB`, `3466 sam…`) y al rato vuelve la etiqueta. El arco va desde el mínimo hasta el valor.
- La tarjeta del Channel EQ no lleva perillas, sino una miniatura de la curva con la escala de frecuencias (`171`). Apagado, la curva se sigue viendo.
- Stereo Out ofrece además Mastering, con una varita.

## Channel EQ (`163` a `170`)
- Vista grande de un plug-in: volver, botón de encendido azul, nombre y preajuste, automatización y `···`. Abajo, una barra con los plug-ins de la pista como pestañas, la activa con borde blanco, y `+`.
- Fondo azul muy oscuro. Ocho bandas arriba con el icono de su forma: corte de graves (apagado, gris), estante naranja, campanas amarilla, verde, turquesa y azul, estante morado y corte de agudos (apagado, gris).
- Escala horizontal logarítmica de 20 a 20k; a la izquierda la del analizador, 0 a 60; a la derecha la de ganancia, ±15.
- Cada banda es un punto de su color sobre la línea, tenue si no está elegida. **Al elegirla**, el punto se agranda con halo, su icono recibe fondo, la curva toma su color con relleno desde 0 y sale una franja vertical translúcida a su alrededor.
- Abajo aparecen Frequency, Gain y Q en el color de la banda (`4160 Hz`, `+3.0 dB`, `1.00`). Sin banda elegida no se muestran (`163`).
- Analizador: dos líneas finas quebradas, una rosada y otra gris, probablemente una por canal. Se apaga con Analyzer.
- Sin analizador (`166`) desaparecen las líneas, el botón queda apagado y la escala izquierda pasa a ser la de ganancia, ±15.
- **Corte de agudos (`167`, `168`):** rosa fuerte; en vez de Gain muestra Order (`24 dB/Oct`). El relleno cubre lo que quita, de 0 hacia abajo.
- **Corte de graves (`169`, `170`):** rojo, también con Order (se vieron 12 y 18 dB/Oct). Con Q 0.10 la curva cae suave; con 0.71, a casi la misma frecuencia, el codo es mucho más marcado.
- Una banda de corte apagada tiene el icono gris; al usarla se enciende con su color y lo conserva al pasar a otra.
- Cada banda conserva su relleno, atenuado, al elegir otra. Encima se dibuja la curva total, con la ganancia general, como línea clara y relleno azul (`166`).
- El analizador muestra el sonido ya filtrado: con el corte a 63 Hz, los agudos desaparecen de él (`168`).
- Gain general en una barra vertical a la derecha. Al subirla, toda la zona entre 0 y ese nivel se llena de azul (`165`).
- Con la pista reducida a una línea, un punto hace de medidor: verde, y naranja con más nivel (`165`).

## Pista silenciada (`172`)
- El botón M se llena de celeste (`#0194c0`) con la letra blanca.
- La región pierde el color: título gris (`#999b9a`), cuerpo gris oscuro (`#323335`) y onda gris clara. El icono de la pista sigue azul.
- El medidor queda vacío aunque la reproducción siga.

## Animaciones medidas (`173` a `184`)
Grabado el 25-12-2026: 50 s de vídeo de la ventana duplicada, hasta 60 fotogramas por segundo (1970 en total). Los intervalos son de 17 a 50 ms y el duplicado puede saltarse o retrasar fotogramas: error de unos ±35 ms. Las tiras llevan el tiempo de cada fotograma.

| Qué | Duración | Cómo se mueve |
|---|---|---|
| Menú contextual, abrir (`173`) | ~150 ms hasta su tamaño; ~300 ms hasta quedar quieto | Crece desde su esquina de arriba a la izquierda, borroso y transparente al principio. Ancho aproximado: 35 % a los 17 ms, 53 % a los 33, 76 % a los 67, 90 % a los 100, 98 % a los 117. Se pasa un 1-2 % y vuelve |
| Menú contextual, cerrar (`174`, `176`) | ~100-120 ms | Encoge hacia dentro, no hacia la esquina, y se desvanece a la vez. Sin rebote |
| Submenú, abrir / cerrar (`174`) | ~170 / ~100 ms | Sale del borde derecho de su fila, con el mismo crecimiento y desenfoque; al cerrar vuelve ahí |
| Ventanita de color, abrir / cerrar (`177`) | ~230 / ~120 ms | Nace de la casilla de color y vuelve a ella. Frena al final, sin rebote visible |
| Panel inferior: teclado y Mixer (`178`) | 230-270 ms al abrir, 200-250 al cerrar | Se desliza en vertical: arranca suave, corre en medio y frena. La zona de pistas encoge a la vez. Sin rebote |

**Vidrio que reacciona al dedo**
- **Brillo (`179`):** al tocar, el vidrio se ilumina desde el dedo, y lo de detrás se ve más vivo. El brillo medio de esa zona pasa de 65 a 91 en unos 120 ms y se apaga en unos 350 ms.
- **Pastilla (`180`):** sigue al dedo de forma continua, también entre dos filas y sobre las líneas; no salta de fila en fila. Al quedarse quieta se ajusta a la fila. Aparece con un fundido de unos 100 ms.
- **Estirarse como goma (`175`):** al arrastrar el dedo fuera, el panel entero se deforma hacia ese lado: hasta un 8 % más ancho y algo más bajo, con el texto estirado también. Al soltar vuelve en unos 400 ms, pasándose un poco.
- **Rebote de lista (`176`):** al pasarse del final, las filas siguen al dedo cada vez con más resistencia y dejan hueco. El panel también cede: algo más estrecho y más alto (de 200 x 437 a 192 x 460 en la tira). Al soltar vuelve en unos 400 ms.

**Segunda grabación (`181` a `184`)**, 40 s y 1550 fotogramas:
- **El menú nace donde se toca (`181`)** y crece hacia donde hay sitio: aquí, hacia arriba. Llega a su tamaño en ~170 ms y se queda quieto a los ~270. El de la zona vacía (`183`) tarda ~150. Coinciden con la primera grabación.
- **El vidrio se forma mientras crece (`181`):** al principio la región se ve nítida a través del panel; el desenfoque aumenta con el tamaño. Terminado, el verde queda como una banda viva de bordes suaves, y la región gris, como otra banda clara.
- **Submenú (`181`):** empieza a salir unos 30 ms después de que el menú llegue casi a su tamaño, sin esperar a que termine. Al cerrar, los dos encogen a la vez.
- **Lista estirada hacia abajo (`182`):** el título baja con las filas y el hueco sale encima; al desplazarla en el otro sentido, el título se queda y las filas le pasan por encima. Al soltar vuelve a su sitio.
- **Pegar (`183`):** la región nueva aparece en el mismo fotograma en que el menú empieza a cerrarse, ya elegida, sin animación propia.
- **Recortar una región (`184`):** el contenido se corta en vivo, sin encogerse, con una línea guía vertical en el borde que se mueve. Las asas blancas vuelven al soltar.
- **Menú de la zona vacía (`183`):** pegar aquí, en el cabezal o en la posición original; crear región MIDI, de patrón o de Session Player; seleccionar todo, todo en la pista o todo en el ciclo. Traducción mía.

**Corrección:** `71` mostraba el cierre de un menú de valor, que sí vuelve a su origen. Los menús contextuales encogen hacia dentro.

## Falta ver
- Piano Roll: alargar una nota, cambiar su velocidad arrastrando y borrar una sola; los menús Selection y Functions abiertos.
- Live Loops en modo Play: celda en espera de entrar, lanzar una escena, parar y menú de la celda.
- La cuenta previa al empezar a grabar.
- Mixer: mover el paneo y poner un envío.
- Smart Controls de un instrumento y Step Sequencer.
