# Plan: compatibilidad con Logic Pro en los dos sentidos

Aprobado por el usuario el 28-12-2026. Estado al 31-12-2026, revisado contra el código: hechas las fases 0, 2, 3 y 6; la 1, casi completa (`logicx-campos.md`); la 4, para los plug-ins de JUCE; de la 5, Flex, colores, Track Stacks, tomas, comps, alternativas, crossfades y Channel EQ. **Sigue:** conservar lo que no se entiende.

## Objetivo
Todo lo que OpenLogic sabe hacer se lee de un proyecto de Logic y se escribe en uno que Logic abra. Lo que no se pueda usar se ve y se conserva; nunca desaparece en silencio.

## Tres reglas
1. **Nada se pierde.** Al importar se guarda una copia del `ProjectData` original. Al volver a guardar se cambia solo lo que se tocó y el resto se devuelve tal cual, también lo que no entendemos.
2. **Lo no disponible se ve.** Un plug-in que falta ocupa su ranura en gris oscuro, con su nombre y en su orden. No procesa, pero conserva su configuración y vuelve intacto a Logic.
3. **Se comprueba contra Logic,** no contra nuestro lector.

## Qué hay de cada cosa
Sí = OpenLogic lo hace, comprobado en archivos reales. En parte = se dice qué. No = falta hacerlo, y a veces descifrarlo.

| | Leer | Escribir |
|---|---|---|
| Faders y pan | Sí | Sí |
| Mute y Solo del canal, grupos | Sí | Sí |
| Salida de cada canal, buses y auxiliares | Sí; salidas 3–4 en adelante, sin mirar | Sí |
| Envíos: destino, nivel, pre/post, apagado | Sí | Sí |
| Qué efectos hay y en qué ranura | Sí | Sí, si se conoce su AU |
| Efecto apagado (bypass) | Sí | Sí |
| Ajustes de plug-ins de terceros | Los de JUCE | Los de JUCE |
| Ajustes de los plug-ins de Logic | Sí, en los que tocan los nuestros; el resto se guarda | Sí, con lo cambiado aquí; el resto, tal como vino |
| Posición y recorte de regiones | Sí | Sí |
| Notas, controladores, pitch bend | Sí | Sí |
| Automatización de volumen, pan, Mute y envíos | Sí | Sí |
| Automatización de plug-ins: controles | Channel EQ, VST3 y los de Logic que tocan los nuestros | Lo mismo |
| Automatización de plug-ins: encendido y apagado | Sí, si el plug-in tiene Bypass | Sí; sin abrir en Logic |
| Automatización del Mute de un envío | No; se avisa | No |
| Marcadores, tempo, compás | Sí | Sí |
| Tonalidad | Sí | Sí |
| Flex: modo, controles, marcadores y notas | Sí | Sí |
| Tomas, comps y alternativas de pista | Sí; no las tomas de una alternativa inactiva | Sí |
| Fundidos | Sí, rectos: sin su curva | Sí, rectos |
| Crossfades | Sí, si hay audio de sobra | Sí |
| Colores | De pista; los de región, no | Sí: la región lleva el de su pista |
| Track Stacks | Sí | Sí |
| Freeze, Groove, Smart Tempo, Step Sequencer, Articulations | No | No |

## Plug-ins del Mac: COFFEE The Pun, The God Particle…
En el Mac son AU y aquí VST3: el archivo es distinto, pero el plug-in es el mismo.

- **Los dos están instalados en este PC en VST3 y los dos están hechos con JUCE.** Con JUCE, el AU y el VST3 guardan los mismos datos en un envoltorio distinto: se saca la configuración de uno y se mete en el otro. **Comprobado con COFFEE The Pun en los dos programas;** The God Particle, solo en Windows.
- Cada plug-in se reconoce por los códigos de su AU, no solo por el nombre, con una tabla AU ↔ VST3. Los que no estén en ella se buscan por nombre y fabricante.
- La configuración pasa según la familia:
  1. JUCE: directa (los dos de arriba, UAD 1176, Valhalla).
  2. Los que guardan un estado VST3 o VST2 dentro del AU: se extrae.
  3. El resto (FabFilter, Waves, Plugin Alliance, Serum 2…): hay que mirarlos uno a uno. Si no se puede, el plug-in se pone con sus valores de fábrica y **se marca que falta la configuración**, en vez de fingir que está.
- Después de cargarla, se leen los parámetros y se comparan con los de Logic.
- De vuelta, un VST que no exista en AU aparecerá en Logic como no disponible. Eso no tiene arreglo.

## Plug-ins de Logic
OpenLogic solo tiene **Channel EQ**: ese pasará con sus bandas. Compressor, Limiter, Space Designer, Alchemy, Sampler y los demás saldrán en gris hasta que exista una versión propia, en el orden de `logic13-plugins.md`. Una pista de Alchemy tendrá sus notas pero no sonará; se podrá poner otro instrumento sin perder el original.

## Fases
Cada una termina cuando se cumple su prueba.

### 0. Compilar y probar lo ya escrito
`test.logicx` dentro de OpenLogic: pistas, regiones, notas y niveles como en la captura de Logic.

### 1. Proyectos de control
En el macOS emulado, proyectos mínimos que se diferencian en **una sola cosa** (un envío a −6 dB, un efecto apagado, un punto de automatización…). Comparar los bytes descifra las casillas con *Falta*. Sin esto lo demás sería adivinar.
**Prueba:** cada dato de las fases 2 a 5 tiene su sitio confirmado con dos valores distintos.

### 2. Mixer completo
Faders, pan, mute, solo, salidas, buses con su Aux, envíos, orden de efectos, bypass, Stereo Out y ranuras grises.
**Prueba:** los mismos números en las dos ventanas, canal por canal, con ±0,1 dB.
**Estado:** hecho. Once proyectos comparados canal por canal con lo que dice su archivo, sin diferencias (`test.logicx`, dos de control y ocho de Apple). Falta: cambiar un hueco gris por otro plug-in con el ratón (escrito, sin probar) y salidas que no sean la 1-2.

### 3. Automatización
Volumen, pan, mute, envíos y parámetros de plug-ins, con sus curvas, y la automatización de región.
**Prueba:** los puntos caen en el mismo compás y valor.
**Estado:** hecho para volumen, pan, Mute y envíos, de pista y de región (que aquí pasa a ser de pista). La de los plug-ins, controles y encendido, hecha el 30 y el 31-12-2026 (`formato-logicx.md`). Falta el Mute de envío, que el motor no tiene. La escala del Pan no se ha comprobado en Logic.

### 4. Plug-ins de terceros con su configuración
Primero COFFEE The Pun y The God Particle; después las otras familias.
**Prueba:** los mismos valores en su ventana, y un bounce de los dos programas que se anule o quede muy cerca (los que tienen modulación o azar no se anulan).

**Estado (29-12-2026):** COFFEE The Pun va y viene con sus ajustes, **comprobado con el plug-in instalado en los dos**: es el AU `aumf Ch06 Acst` y el VST3 `Ch03`, con el mismo estado y otro número dentro. El UADx LA-2A se reconoce y se carga; sin comparar sus controles. The God Particle, solo en Windows con un proyecto simulado: falta en el Mac. Faltan las familias que no son JUCE (entran con valores de fábrica y se avisa).

### 5. El resto de lo que ya hace OpenLogic
Crossfades, tomas y comps, alternativas, colores, Track Stacks, Freeze, Groove, Dynamics de región y Channel EQ.
**Prueba:** una tabla con cada función en Sí, En parte o No; ninguna sin mirar.
**Estado (29-12-2026):** hechos Flex, los colores de pista y los Track Stacks. Después, crossfades (30-12), y tomas, comps, alternativas y Dynamics (31-12). Faltan Freeze y Groove.

### 6. Guardar como `.logicx`
- **Si el proyecto vino de Logic:** se modifica su propio `ProjectData`. Es lo más seguro y va primero.
- **Si nació en OpenLogic:** se parte de un proyecto vacío de Logic y se añaden pistas.
- Dentro va también el proyecto completo de OpenLogic. Si Logic lo cambia después, se lee lo de Logic y se conserva lo que Logic no entiende, como los VST.
- Se guarda en un archivo nuevo y solo se sustituye el anterior si sale bien. **Nunca se escribe encima de un proyecto hecho en Logic sin dejar copia.**

**Prueba:** Logic 13 lo abre sin avisos, con el mismo mixer, regiones, notas y automatización.

**Estado (29-12-2026):** *File ▸ Export ▸ Logic Project…* (y `export_logic` en el servidor MCP) escribe siempre un proyecto nuevo y nunca encima de otro. *Paper Moons*, nacido en OpenLogic, abre en Logic 13 sin avisos. Tres diferencias con lo planeado:
- Se escribe siempre desde el proyecto vacío, también si vino de Logic: **lo que OpenLogic no entiende no vuelve** (tomas, Live Loops, ajustes propios de región). El original no se toca, y su `ProjectData` sigue copiado en la carpeta `logic`.
- No lleva dentro el proyecto de OpenLogic, así que un `.logicx` no sustituye al guardado normal.
- Un plug-in sin AU conocido no se escribe; se avisa con su nombre.

### 7. Ida y vuelta
Logic → OpenLogic → Logic, y al revés, sin tocar nada y tocando una cosa.
**Prueba:** solo cambia lo que se tocó. Cuando se cumpla, `.logicx` pasa a ser el formato de *Save*; hasta entonces es una opción aparte.

## Riesgos
- **El formato no es público** y cambia con cada versión. Se apunta a Logic 13; una versión no conocida se abre con aviso y no se sobrescribe.
- **Los Session Players** son lo menos conocido. Pueden quedarse en conservar sin editar.
- **La suma del audio** no será idéntica aunque coincidan los números: son motores distintos.
- **El emulador** sirve para saber si Logic abre el archivo y qué valores muestra, no para juzgar el sonido.

## Qué hace falta de fuera
1. Un proyecto de un Mac con **The God Particle**, con algún control movido, y una captura de su ventana. COFFEE The Pun ya está comprobado.
2. ~~Los datos base de LogicProFormatWriter~~: no hicieron falta; basta el proyecto vacío propio.
