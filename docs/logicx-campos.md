# Campos de `ProjectData` confirmados en Logic 13

Proyectos de control hechos el 29-12-2026 en el macOS emulado: un proyecto de cuatro pistas (`ctl.logicx`), guardado tras cada cambio, comparando bytes. Los desplazamientos se cuentan desde el cuerpo del registro (tras la cabecera de 36 bytes).

## Canal (`AuCO`)
| Dónde | Qué |
|---|---|
| `+0x04` | Tipo: `40` audio, `41` entrada mono, `42` Aux, `43` instrumento, `44` salida mono, `45` bus, `46` Master (los siguientes son Folder Stacks), `49` par de entradas, `4c` par de salidas |
| `+0x06` | Número dentro de su tipo, desde 0 |
| `+0x56` | Aux: 1 = entrada estéreo |
| `+0x58` bit 0 | Solo |
| `+0x5a` bit 0 | Mute |
| `+0x5a` bit 1 | Callada por el Solo de otra: no es Mute, no importarlo |
| `+0x5c` u16 | Salida: `0` Stereo Out, `FFFF` ninguna; si no, bus + pares de salidas − 1 |
| `+0x5e` u16 | Entrada de un Aux: bus + pares de entradas − 1 (estéreo) o + entradas mono − 1 (mono) |
| `+0x74` u32 | Fader, 24 bits de fracción |
| `0x84 + 4·u16(+0x1a) + 20` | `FF` y los 16 bytes del identificador; detrás, los de los buses de su entrada y su salida |
| `+0x7b` | Canales: 1 mono, 2 estéreo |

**Los buses se numeran detrás de las salidas o entradas del dispositivo**, contando los canales de cada tipo que hay en el archivo. `ctl` tiene un solo par y por eso parecía el número directo. Comprobado con los identificadores en los proyectos de Apple y en `test.logicx`.

`Envi+0x18`: grupo (1 = Grupo 1). Se lee como máscara, un bit por grupo, porque un canal puede estar en varios; falta comprobarlo con otro valor.

## Bloques de un canal (`AuCU`)
`+0x04` u16 es el tipo: `0` envío, `1` efecto, `2` efecto MIDI, `5` instrumento, `7` datos de la interfaz. `+0x06` u16, su orden dentro del tipo. El canal es el u16 alto de la cabecera (`+0x0c` del registro).

## Envío (76 bytes; 44 en proyectos antiguos)
| Dónde | Qué |
|---|---|
| `+0x10` / `+0x12` | `1,0` Post Pan · `0,0` Post Fader · `0,1` Pre Fader |
| `+0x13` | 1 = envío apagado |
| `+0x14` u16 | Bus + salidas mono − 1 |
| `+0x18` u32 | Nivel, misma escala que el fader (−22,5 dB comprobado) |
| `+0x3c` | Identificador del bus (solo en los de 76) |

## Plug-in (`AuCU`)
`+0x70`: 1 = Bypass. Los parámetros de los de Apple son floats seguidos (Limiter On del Compressor en `+0xf8`).

## Automatización
Eventos de 16 bytes en una secuencia por pista. Su nombre se traduce (`*Automatización`): no buscarla por el texto.

| Dónde | Qué |
|---|---|
| `+0x00` | `50` canal, `51` primer insert… |
| `+0x02` u16 | Fracción de tick (1/65536) |
| `+0x04` u32 | Posición, con origen 38400 |
| `+0x08` u32 | Valor, 24 bits de fracción. Volumen: igual que el fader |
| `+0x0c` | Parámetro: 7 volumen, 9 Mute, 10 Pan (escala 0–127 como el canal, sin comprobar en Logic), 28 envío 1 y siguientes, 56 bypass del insert 1 y siguientes (1 = apagado; deducido de `v024`, encendido y con un 0), 72 Mute del envío 1 (1 = mudo, igual); en un insert, el índice del parámetro (0 = Threshold del Compressor) |
| `+0x0f` bit 6 | Punto de relleno: Logic guarda la rampa interpolada (1450 eventos para dos puntos). Saltarlos |

Entre dos puntos, el volumen va en línea recta en el valor guardado, no en dB. `AuEv+0x08` guarda el máximo de cada parámetro.

**De región:** la misma lista de eventos, con el origen en el principio de la región. En una de audio está en la secuencia `RBA Sequence` a la que apunta su colocación (`+0x20`); en una MIDI, entre sus notas.

## Pistas
| Dónde | Qué |
|---|---|
| `Envi+0x9b` | Color: 1–24 la segunda fila de la paleta, 73–96 la primera (probado 1, 16, 73, 96). Las filas 3 y 4 serían 25–72 |
| `AuRg+0x03`; `MSeq`, 9 bytes tras el nombre | Color de la región, con los mismos números |
| `Trak+0x0e` | Nivel de anidado. La pista principal de un stack es la que tiene detrás otras más adentro (`+0x02` no lo marca) |

Summing Stack: la principal es un Aux que entra por un bus, y las hijas salen por él. Folder Stack: canal propio sin bus; en las hijas, `AuCO+0x6e` = 1.

## Marcadores
Logic guarda `Marcador ##` y cambia `##` por el número: el importador tiene que hacer lo mismo.

## Región (evento de colocación)
| Dónde | Qué |
|---|---|
| `+0x0d` bit 1 | Loop |
| `+0x31` | Dynamics: 0 Fixed, 1 25 %, 2 50 %, 3 75 %, 4 88 %, 5 94 %, 6 100 %… |
| `+0x34` | MIDI: velocidad. Audio: ganancia en dB |
| `+0x35` | Transposición, también en audio: ahí la hace Flex, y Logic lo enciende solo al ponerla |
| `+0x36` | Gate, misma lista que Dynamics |
| `+0x3c` | Audio: retardo en ticks. Negativo, supuesto con signo: sin ver en Logic |

Se cuentan con un nombre de 13 o 14 letras; detrás del nombre (relleno a par) son `0x20` menos: el retardo está en `+0x62`. En el `MSeq` de la región MIDI: `+0x68` cuantización, `+0x72` Swing (× 10 desde 50 %), `+0x74` Flam, `+0x76` Strength − 100, `+0x78` Range, `+0x7a` Velocity, `+0x7c` Length, `+0x82` retardo.

Cuantización, con signo: 1/1 −13, 1/4 −10, 1/4 T −9, 1/8 T −7, 1/16 −6, 1/16 Swing A −15. Deducidos, sin probar: 1/2 T −11, 1/2 −12, 1/8 −8, 1/16 T −5, 1/32 −4.

Con ellos, las notas se guardan como se tocaron y Logic las mueve al sonar. **Swing:** el valor es (% − 50) × 10 y mueve uno de cada dos puntos. **−15**, Swing A, es el 50 % (manual de Apple). **Dynamics y Gate:** 6 es sin cambio; los dos a 0, sin poner. Dynamics Fixed es fuerza 64 (manual), y de ahí se deduce que los porcentajes van alrededor de 64. **Q-Range positivo:** solo se mueven las notas que se alejan más de esa distancia, según el manual actual; el de Logic 9 dice lo contrario.

## Tomas y alternativas
Según el apartado 41 y 42 de `PROJECTDATA_FORMAT.md`; las tomas, comprobadas con `TAKES3`.
- Carpeta: su secuencia tiene un carril por toma (`Trak`, tipo 1) o comp (tipo 6). Bit `0x10` en `+0x0c` de la colocación, no suena; `0x100` en la de la carpeta, abierta. `AuRg+0x04`, el número de toma que enseña Logic.
- Alternativas: filas de la secuencia `Track Alternatives`, con el identificador y el canal de su pista. Contando desde la cabecera, `+0x30` es su número (1 = A) y `+0x58`, su nombre: el índice (>> 16) de un `TxSq` de tipo `0x20`. La documentación dice 4 × ese índice, y no: comprobado con `UNPACK`, hecho por Logic.
- **Al escribirlas** (comprobado abriéndolas en Logic 13). En el `MSeq` de la carpeta, tras el nombre: `+0x44` = `42` de audio o `22` MIDI; `+0x7b` = `54`; `+0x7e` = `10` o `400`; `+0xc0` = 1 si es de audio; `+0xd2` y `+0xfa` = 1. Sin eso, Logic la trata como una carpeta normal. En cada región MIDI: `+0xcc` canal, `+0xd4` menos la fila y `+0xd8` 4 × la secuencia que la contiene.

## Flex
En el `Envi` de la pista, 242 bytes después del nombre (relleno a par), y repetido en +244: 2 Slicing, 4 Rhythmic, 5 Monophonic, 6 Polyphonic, 8 Tempophone, 9 Speed, 10 Flex Pitch. El byte siguiente es 0 en Monophonic y Speed, 1 en Polyphonic, 2 en Tempophone y 3 en Slicing, Rhythmic y Flex Pitch.

Desde +246, tres u32 con los controles del modo. **No valen a cero:** en Flex Pitch, el segundo a 0 baja los formantes 24 semitonos.

| Modo | Primero | Segundo | Tercero |
|---|---|---|---|
| Flex Pitch | Formant Track × 100 | Formant Shift: 48 + 2 por semitono | 0 Process always, 1 Keep Unvoiced Formants |
| Polyphonic | Complex | | |
| Slicing | Fill Gaps | Decay | Slice Length − 1 |
| Rhythmic | Loop Length | Decay | 100 + Loop Offset (ms, negativo) |
| Tempophone | Grain Size: 0,1 · e^(0,0860 · n) ms, 72 = 49 ms | Crossfade | |

Decay es 0,1 · e^(0,0612 · n) segundos, y 49 es `inf`. Percussive, de Monophonic, va aparte: `Envi+0x9a`, bit `20` = apagado. Leído en el inspector de Logic con proyectos de valores conocidos.

Notas y marcadores van detrás de la colocación de la región, 80 bytes cada uno, y con `88` en `+0x17`, `+0x27`, `+0x37` y `+0x47`. La colocación lleva entonces `01 a0` en `+0x0e` y el bit 7 en `+0x30`. Muestras y ticks se cuentan **desde el principio de la región**, con signo: lo de antes del recorte es negativo.

| Dónde | Qué |
|---|---|
| `+0x00` i32 | Muestra del audio |
| `+0x05` | `40` nota, con `20` si trae los puntos de abajo; `00` marcador |
| `+0x06` bit 7 | Seleccionada |
| `+0x0a` u16 + `+0x0c` i32 | Tick al que cae, con fracción. Si no coincide con la muestra, está movido |
| `+0x10` u32 | Duración en muestras |
| `+0x14` i16 | Gain, en décimas de dB |
| `+0x1c` float | Lo que la llevó a su sitio (Pitch Correction, Scale Quantize), en semitonos. **La nota suena a `+0x28` + `+0x1c` + `+0x20`** |
| `+0x20` float | Lo que se movió a mano, en semitonos: la tecla y Fine Pitch juntos |
| `+0x28` float | Altura detectada, en nota MIDI |
| `+0x30` float | Vibrato: 0 es el 100 %, 0,4 el 140 % |
| `+0x40` float | Pitch Drift del principio, en semitonos |
| `+0x48` float | Formant Shift, partido por 100 |
| `+0x4c` float | Pitch Drift del final |
| `+0x05` bit `20` | Va pegada a la siguiente |
| `+0x25`, `+0x35`, `+0x45` u16 **big-endian** | Dónde empieza el paso a la siguiente, su mitad (la frontera) y dónde acaba. En bloques de 64 muestras desde el principio de la nota |

**La duración de `AuRg` (`+0x16`) es la del trozo de archivo, no la que se oye.** La región acaba donde cae ese punto, casi siempre con un marcador justo ahí. Comprobado en un proyecto real: los finales caen en la rejilla o en el principio de la región siguiente, y donde los pinta la imagen de su ventana.

**Los puntos de fuera del recorte también cuentan:** los bordes suelen quedar entre dos de ellos, y se interpola en línea recta. Todos sujetan el tiempo, notas y marcadores, en cualquier modo. Si el audio se adaptó al tempo, el cambio va ya en los puntos (112 → 108,5 BPM: 1,0323).

**La altura detectada es la del archivo, con La = 440 Hz y sin contar el Varispeed.** El Varispeed de Logic actúa al final, después de los efectos, y sube **todo**: con +52 cents, una voz y un bajo salen +52 en su Bounce. Exportar pistas no lo aplica. Medido en Logic 13 el 31-12-2026; lo anotado antes (que no movía los instrumentos) era falso.

**El paso entre notas pegadas**, medido contra 200 notas exportadas por Logic (3,6 cents de mediana fuera del paso y 9 dentro): lo que se cambia va de una nota a la otra en coseno, con la mitad en el segundo tiempo; el centro del vibrato, igual; y el vibrato se multiplica por 1 − sen(π·x), o sea que en la mitad queda como se cantó.

En los modos de tiempo, lo que va detrás del último marcador se desplaza con él y la región se alarga; para que no pase, un marcador en el final. **Solo los principios de nota son anclas.** Al mover una nota, Logic pone un marcador en su final para que no cambie de largo, y la anterior se estira hasta ella. Leído editando un control distinto en cada nota (`referencias/logicx-control/flex/`).

## Al escribir proyectos grandes (visto en Logic 13, 30-12-2026)
Con pocos canales no se notaba ninguna de las dos cosas:
- **`AuFl`, `LFUA + 0x1fc` u16:** cuántos trozos (`AuRg`) tiene el archivo. Logic olvida los que pasan de esa cuenta.
- **`MSeq` de la secuencia 2:** su alto también es 60 × filas, como el de la 1. Si es menor, la automatización de los canales que no caben va a parar a otro.
- `Trak+0x02` bit 0 y `Envi+0x50`: la pista elegida. **No es que el grupo esté cerrado:** eso no está en la canción.

## Vistos en un proyecto real (Logic 11.0, 29-12-2026)
| Dónde | Qué | Seguridad |
|---|---|---|
| Colocación de audio, `+0x28` u16 bajo | Número de recorte (`AuRg`), no el alto | 62 de 62 encajan, y Logic enseña los mismos nombres |
| `Envi+0x62` / `+0x63` | En una subpista de kit: la nota a la que responde y la que toca | 23 de 23 coinciden con la nota base de su Quick Sampler |
| `Envi+0x94` u16 | Icono de la pista. `11a8` bombo, `11ab` caja, `11ae` charles, `11ff` micrófono… | Por los nombres de 14 proyectos |
| `Song+0x1c3` / `+0x1c4` / `+0x1c9` | Varispeed: encendido, razón (float) y modo | Encendido y razón, sí; modo, deducido |
| Colocación, `+0x43` = 4 a 6 y `+0x48` | Tipo de crossfade con la región siguiente y su largo en ms | Que el largo se reparta a los dos lados, deducido |
| Channel EQ: detrás de `GAMETSPP`, 51 o 52 floats | Desde el 1, cuatro por banda: encendido, frecuencia, ganancia (en los cortes, pendiente en pasos de 6 dB) y Q. El 33, Gain | 181 ecualizadores con valores coherentes |
| Sampler y Quick Sampler | Un `.exs` dentro del registro: trozos `01 01 00 tipo`, tamaño, y `TBOS` + nombre en `+0x10`. Tipo 1 zona, 2 grupo, 3 muestra, 4 parámetros | Nota base, principio, final y volumen, sí; filtros y envolventes, sin mirar |
| Automatización de plug-ins | Evento `51` + número de efecto, con el valor de 0 al máximo que dice su registro `AuEv` | Leída en este proyecto, y escrita y vista en Logic 13 |
| `AuEv`, detrás del `Envi` de su canal | Cabecera `+0x0a` el efecto (`51`…), `+0x0e` el parámetro; cuerpo `+0x08`, el máximo en el byte alto: 127 en volumen, y 1 en Mute y bypass, que van con `50`. Sin él, Logic no enseña la curva | Visto en Logic 13 |
| Channel EQ, automatización | El parámetro *n* es el float *n* + 1. Ganancia de −24 a 24; Q de 0,1 a 100 y frecuencia de 20 a 20000, en escala logarítmica | Ganancia y Q vistos; frecuencia, deducida |
| Quick Sampler y Sampler, parámetros (tipo 4) | Cien números y cien valores: el 7 es el volumen en dB, y el 90, lo que baja la nota más floja | Bombo a 0,2 dB del de Logic |

Zona, desde su principio: `+0x54` banderas (bit 0 one shot), `+0x55` nota base, `+0x56` afinación, `+0x58` volumen en dB, `+0x5a`/`+0x5b` teclas, `+0x60`/`+0x64` principio y final, `+0xb0` muestra. Quick Sampler tiene una por modo, con su nombre (*Classic Zone*, *OneShot Zone*…).

## Para escribir (comprobado abriéndolo en Logic 13)
Bastan `Resources/ProjectInformation.plist`, `Alternatives/000/MetaData.plist`, `Alternatives/000/ProjectData` y `Media/Audio Files/`. Las tablas internas de `Song` las rehace Logic al abrir; solo se cambian `+0x5c` (canal más alto, ×65536) y el tempo.

La cabecera de cada registro, después de su etiqueta: `+2` tipo, `+4` u32 índice, `+10` u16 tira o trozo, `+14` u16 hueco o fila.

| Dónde | Qué |
|---|---|
| Segundo `AuCn` | `+0x1a` tiras −1, `+0x1c` audio, `+0x20` Aux, `+0x22` instrumentos, `+0x28` Master y carpetas; desde `+0x80`, un u32 = 1 por tira |
| `AuCO+0x84` | Un u32 por hueco (`+0x1a` de ellos, 1 = ocupado) y cinco más; `ff`; 16 bytes propios, 16 de la salida y 16 de la entrada |
| Hueco de un `AuCU` | Envíos desde 0; efectos desde 1 + máx(1, envíos); uno de tipo 7 al final, desde el 8 |
| Identificadores | Stereo Out `ee00000000008000800c…`, entrada mono 1 `ee000000000080008001…`, nada = ceros. Un bus usado tiene el suyo, y es el mismo en su tira, en quien sale a él y en sus envíos |
| `Envi` tras el nombre | u16 tira desde 1; `+3` orden de audio o `ff`; `+287` los 16 bytes de su tira |
| `Envi+0x2d` | 2 audio y Aux con pista, 1 instrumento, 0 solo en el Mixer |
| `MSeq` 1, tras el nombre `+10` | Alto de la lista de pistas: 60 × filas. Si es menor, Logic no enseña las que no caben |
| Secuencia 2 | Una fila por canal, y un evento que lleva a la secuencia con su automatización |
| Automatización | Logic escribe también la rampa: un punto oculto (`40`) cada 16 ticks |
| Plug-in de terceros | `AuCU`, como lo escribe Logic 13: `+0x00` = 0x1a8; canales en `+0x51`, `+0x54`, `+0x76`, `+0x77`, `+0x9c` y `+0xaa`; nombre `+0x78` (11 letras), fabricante `+0x84`, tipo `+0x88` y código `+0x8c`, los tres al revés; `+0x94` = 1; `+0x98` u32 tamaño; `.aupreset` en XML desde `+0xac`, relleno a 4 (contando 2 más); 16 bytes propios y un u32 a 0. Con el formato antiguo (`46ia` + tamaño), Logic pone el plug-in **sin sus ajustes** y no avisa |

Las tiras de *Preview* y *Click* son de Logic: no se reutilizan.

**Paleta:** 96 colores, leídos de una captura en `logic_project_file.cc`.

## Ajustes de los plug-ins de Logic (30-12-2026)
Los números que siguen a `GAMETSPP`, en el orden de `logic_stock.cc`. Salen de comparar los valores de fábrica con los 2800 presets de la biblioteca. Lo dudoso no está puesto.
- **Notas:** cuántas caben en un compás: 4 negra, 5,333 corchea con puntillo, 8 corchea.
- **Compressor, circuito:** 0, 1, 2, 4, 5, 6 y 8, en el orden del menú. El 3 y el 7 no existen (deducido).
- **Pitch Correction:** del 5 al 16, las doce notas desde Do.
- **Sampler, tipo 4:** el 14 es Tune en semitonos y el 15, en cents. Las piezas de un proyecto guardado con sus sonidos llevan el bit `0x40` en el tipo. Zona: `+0x54` bit 3, usa el rango de fuerza (`+0x5d` y `+0x5e`); `+0x68`/`+0x6c` bucle, y `+0x75` bit 0, encendido.

**Pitch Shifter** (`PShft`): el 1 es Mix, el 2 Semi Tones, el 3 Cents, el 6 Delay y el 7 Crossfade. Deducido de cuatro y de los valores de fábrica.

## Sin mirar todavía
*Project Settings ▸ Tuning* (La distinto de 440 Hz y escalas no temperadas): no se importa ni se avisa. Hace falta un proyecto de control. Además: Freeze, Groove Track, Track Alternatives, Step Sequencer, articulaciones, Smart Tempo, salidas 3–4 en adelante, más de un envío por canal, fundidos nuevos, tomas y comps al escribir, y panorama independiente del envío.
