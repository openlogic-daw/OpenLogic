# Big Dipper

Reverb y delay de taps, VST3, en `plugins/big-dipper` (30-12-2026). Recrea una máquina de 1978, la Ursa Major SST-282. Desde la 0.7.0 sale en OpenLogic como **Edowave SST-282**, con las tablas de la máquina: lo decidió el usuario el 31-12-2026.

**Estado:** pasa el probador, instalado y probado en OpenLogic (insertar, exportar, guardar y reabrir). **Falta oírlo** y compararlo con una máquina real y con el Audiority UM282, del que tiene que diferenciarse.

## De dónde salen los datos
| Parte | Fuente |
|---|---|
| Filtros, ganancias, conversor, condensadores | Esquemas ANA-1 y ADA-1 del manual de servicio (archive.org) |
| Tiempos y movimiento de los taps | `rom.h`, leído de los chips de una máquina. En el repositorio desde el 31-12-2026. Sin él se usan los de la patente caducada US 4268717 y, para los demás programas, unos nuestros (`taps.h`) |
| Recorrido de las perillas | Las marcas en dB del panel encajan con potenciómetros lineales de 50K cargados |

## El sonido
- Una memoria de 4096 muestras a 16 kHz. La parte analógica va a 96 kHz.
- **24 taps:** 8 se escuchan (impares a la izquierda), 15 se mueven y alimentan la reverb, 1 hace el eco. Los que se mueven saltan de muestra en muestra, sin suavizar.
- **Conversor de 11 bits dentro del lazo:** signo, cuatro rangos y 8 bits. Sus rangos empiezan en −30, −15,6 y −6,5 dB, que son las luces del panel. El siseo solo suena mientras hay señal o justo después.
- **Condensadores de 4,7 µF en el lazo:** sin ellos, Long con Feedback a 10 crece solo a 3 Hz.
- Direct no pasa por la memoria: con Input en 5 y Direct en 0 dB, la señal sale idéntica.

## Medido
| Qué | Resultado |
|---|---|
| Room 3 | taps en su sitio, 0,7 ms tarde por filtros y cambio de frecuencia |
| Tono | plano ±1,5 dB de 200 Hz a 7,3 kHz; −51 dB en 8,5 kHz |
| Distorsión y ruido, 1 kHz | 0,07 % (del aparato se publica menos de 0,1 %) |
| Reverb Long, Feedback 5, 7, 9, 9,7 y 10 | 0,7, 1,0, 1,9, 3,1 y 5,0 s (publicado: hasta 3,5 s) |
| Reverb Medium, 5, 7, 9 y 10 | 0,7, 0,9, 1,6 y 4,2 s |
| 44,1, 48, 96 y 192 kHz | misma reverb |
| Gasto | 4 s de sonido en unos 70 ms |

## El panel
Dibujado por código a partir de una foto enderezada, con las perillas y las teclas vistas un poco desde arriba. El nombre que se ve se puede cambiar en una copia propia con `brand.h`, que no está en el repositorio. Detalles que no se ven a primera vista:
- El botón azul suelto cambia de fila: pulsado, Rooms y Combs; fuera, Delay Clusters y Space Repeats.
- **Push To Set** pulsado: el eco sigue a su perilla. Fuera: conserva el tiempo aunque se mueva.
- **Power** apagado deja pasar el sonido sin tocarlo.

## Supuesto, por confirmar
- Que el juego de taps más largos sea Long.
- Comb 38 trae 85 ms donde la serie pediría 95. Se ha dejado como está.
- El nivel de entrada: 0 dBFS a −6 enciende la luz roja con Input en 5.
- La luz junto a Echo Delay Time se usa como la de encendido.

## Pendiente
- En una pista mono sale en mono; en estéreo o en un bus, en estéreo. Falta el *Mono → Stereo* de Logic.
- La base común (`plugins/comun`) ya admite efectos: `About::effect`, luces, textos propios y botones que alternan. Sirve para el Compressor.
