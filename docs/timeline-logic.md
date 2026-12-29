# Línea de tiempo: cabezal y Snap en Logic 13

Medido el 28-12-2026 en el Logic 13 del usuario (macOS emulado), con el LCD en *Beats* para ver división y tics. 4/4, división 1/16. Los píxeles son de la pantalla de ese PC. Lo que no se vio en el programa lleva su fuente.

## El cabezal se pega a la rejilla
Va a la línea **más cercana**, con los tics a cero, y el LCD lo sigue al arrastrar. Depende del menú Snap de su zona:

| Snap | Qué hace el cabezal |
|---|---|
| Smart | Depende del zoom (tabla siguiente) |
| Bar | De compás en compás; cambia pasada la mitad |
| Off | Libre: `5 2 4 89`, `5 3 1 128` |
| Beat, Division, Ticks, Frames, Samples | Sin medir |

**Con Smart**, la parte más corta que mida unos 6 px o más:

| Ancho de un compás | Paso | Ancho del paso |
|---|---|---|
| 12 px | compás | 12 px |
| 47 px | tiempo | 11,7 px (la corchea serían 5,8) |
| 66 px | corchea | 8,3 px |
| 124 px | semicorchea | 7,8 px |
| 198 px (Piano Roll) | fusa | 6,2 px |

- El Piano Roll hace lo mismo con su propio zoom y su propio Snap.
- La regla no enseña ese paso: a 124 px solo dibuja los tiempos y el cabezal va por semicorcheas.
- **Clic corto** en la mitad inferior de la regla: obedece al Snap igual que el arrastre.
- **Clic mantenido** sin mover: cayó siempre en una semicorchea, también con Off y con Bar (3 de 3 y 1 de 1). No se ha copiado.
- `Control+Shift` al arrastrar lo suelta de la rejilla: lo dice un foro y el manual para los demás elementos. No se pudo probar en el emulador.
- El primer movimiento de 2 a 7 px a veces no lo mueve. Sin explicar; puede ser del emulador.

## Mover una región
Medido con un clap de una semicorchea (*Clap 2 - Burlington*), Snap en Smart. **La misma regla que el cabezal:** el paso más corto que mida unos 6 px o más.

| Ancho de un compás | Paso | Ancho del paso |
|---|---|---|
| 70 px | corchea | 8,7 px |
| 97 px | semicorchea | 6,1 px |
| 207 px | fusa | 6,5 px |

- Mientras se arrastra, una etiqueta dice *Position*, *Length*, *Track* y cuánto se ha movido (`+0 0 1 0`). El LCD enseña la posición de la región.
- La original se queda atenuada en su sitio.
- Una región que empezaba en `1 1 1 121` fue a `1 2 1 1`: valor absoluto. Con esa región MIDI los saltos parecieron de tiempo en tiempo a 66 px; con el clap, no. Sin explicar.
- **Repeat Once (`⌘R`)** pone la copia justo donde acaba la región, no en la rejilla: el clap de `1 2 3 1` dejó la copia sobre `1 2 4 70`. OpenLogic ya hace lo mismo.

## Según el manual de Logic 13, sin mirar en el programa
- También se ajustan los localizadores del ciclo, los loops que se arrastran y los puntos de automatización.
- `Control` al arrastrar usa la división; `Control+Shift`, tics o samples según el zoom.
- `Shift`+clic en la zona vacía lleva allí el cabezal. En el emulador no lo movió; puede que `Shift` no llegara.
- `Option`+clic en un marcador lleva el cabezal a su principio.
- Fuentes: `support.apple.com/guide/logicpro/lgcpf7c0f66a/mac` y `lgcp0f34ca7a/mac`.

## En OpenLogic
Compilado y visto el 28-12-2026 en una copia de *Prueba VST*: regiones por semicorcheas (188 px por compás), un hi-hat soltado del Browser en `3 2 3 1` (95 px), cabezal en `2 2 1 1` exacto y libre con Snap apagado. **Sin probar:** el Piano Roll, `Control+Shift` y otros compases. El 26-12-2026 se había soltado de la rejilla porque «saltaba» (`fallos.md`); el usuario ha pedido volver a como es en Logic.
- `Editor::logic_playhead_line` calcula la línea; `logic_snap_playhead` aplica el Snap de Tracks y `NoteGrid::playhead_target`, el del Piano Roll.
- Sigue al ratón sin esperar al motor, como desde el 26-12.
- El límite de 6 px se mide en píxeles del diseño.
- **Regiones y sonidos que se sueltan:** `Editor::snap_to_grid` usa la misma función (`logic_grid_line`). Antes, con Smart, a menos de 192 px por compás solo caían en los tiempos, y el paso dependía también de lo que dibujaba la regla, incluso con Snap en *Division*.
- Ya no hay un límite de 25 px para pegarse: con Snap encendido solo se cae en las líneas.
- `,` y `.` siguen como estaban.

## Falta mirar en Logic
- [ ] Ciclo, regla secundaria y Marquee Ruler.
- [ ] Beat, Division y Ticks con el cabezal.
- [ ] Recortar, cortar y repetir por el borde: con qué paso.
- [ ] Desplazamiento de la vista al llevar el cabezal al borde.
