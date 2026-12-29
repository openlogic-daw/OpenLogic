# Plan: compatibilidad con Logic Pro en los dos sentidos

28-12-2026, aprobado por el usuario. **Hecha la fase 0** (29-12-2026): la importación básica de `formato-logicx.md` está compilada y probada. **Fase 1 casi completa**: campos en `logicx-campos.md`, versiones en `referencias/logicx-control/`; lo que falta está al final de ese documento. **Fases 2 y 3 hechas al leer** (29-12-2026), con las salvedades que se dicen en cada una. **Fase 4 hecha para los plug-ins de JUCE y fase 6 hecha como exportación** (29-12-2026).

## Objetivo
Todo lo que OpenLogic sabe hacer se lee de un proyecto de Logic y se escribe en uno que Logic abra. Lo que no se pueda usar se ve y se conserva; nunca desaparece en silencio.

## Tres reglas
1. **Nada se pierde.** Al importar se guarda una copia del `ProjectData` original. Al volver a guardar se cambia solo lo que se tocó y el resto se devuelve tal cual, también lo que no entendemos.
2. **Lo no disponible se ve.** Un plug-in que falta ocupa su ranura en gris oscuro, con su nombre y en su orden. No procesa, pero conserva su configuración y vuelve intacto a Logic.
3. **Se comprueba contra Logic,** no contra nuestro lector.

## Qué hay de cada cosa
Se sabe = comprobado en archivos reales. Indicio = se ve en los bytes, falta confirmarlo. Falta = hay que descifrarlo.

| | Leer | Escribir |
|---|---|---|
| Faders y pan | Se sabe (volumen con decimales) | Se sabe |
| Mute y solo del canal | Falta (hay una pista publicada para mute) | Falta |
| Salida de cada canal, buses y auxiliares | Indicio | Falta |
| Envíos: destino, nivel, pre/post | Falta | Falta |
| Qué efectos hay y en qué ranura | Se sabe | Falta |
| Efecto apagado (bypass) | Falta | Falta |
| Ajustes de plug-ins de terceros | Indicio: Logic guarda el preset AU entero | Falta |
| Ajustes de los plug-ins de Logic | Falta, uno a uno | Falta |
| Posición y recorte de regiones | Se sabe | Se sabe |
| Notas, controladores, pitch bend | Se sabe | Se sabe (notas) |
| Automatización de volumen, pan, envíos y plug-ins | Indicio: canal y ranura en el tipo de evento, parámetro y valor detrás | Falta |
| Marcadores, tempo, compás | Se sabe | Se sabe |
| Tonalidad | Se sabe | Se sabe |
| Tomas, comps y alternativas de pista | Se sabe | Se sabe |
| Fundidos y crossfades | Se sabe | Se sabe |
| Colores | Se sabe el número; falta la paleta | Falta (otro proyecto lo intentó y Logic rechazaba el archivo) |
| Track Stacks, Freeze, Groove, Smart Tempo, Flex Time y Pitch, Step Sequencer, Articulations | Falta | Falta |

## Plug-ins del Mac: COFFEE The Pun, The God Particle…
En el Mac son AU y aquí VST3: el archivo es distinto, pero el plug-in es el mismo.

- **Los dos están instalados en este PC en VST3 y los dos están hechos con JUCE** (visto en sus archivos). Con JUCE, el AU y el VST3 suelen guardar los mismos datos en un envoltorio distinto: se saca la configuración de uno y se mete en el otro. Es lo esperado, **no está probado**.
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
**Estado:** hecho para volumen, pan, Mute y envíos, de pista y de región (que aquí pasa a ser de pista). Falta la de los parámetros de plug-ins, que va con la fase 4, y la de Bypass y Mute de envío, que el motor no tiene. La escala del Pan no se ha comprobado en Logic.

### 4. Plug-ins de terceros con su configuración
Primero COFFEE The Pun y The God Particle; después las otras familias.
**Prueba:** los mismos valores en su ventana, y un bounce de los dos programas que se anule o quede muy cerca (los que tienen modulación o azar no se anulan).

**Estado (29-12-2026):** COFFEE The Pun y The God Particle se reconocen por los códigos de su AU y entran con sus ajustes. Probado en Windows con un proyecto simulado: COFFEE conserva su estado byte a byte, y los 11 parámetros de The God Particle vuelven iguales tras exportar e importar. Logic 13 reconoce la ficha escrita como la de un AU que no está instalado. **Sin confirmar:** un proyecto hecho en un Mac que los tenga, y que ese Mac cargue los ajustes que escribimos. El emulado solo tiene los de Logic. Faltan las familias que no son JUCE (entran con valores de fábrica y se avisa) y la automatización de parámetros.

### 5. El resto de lo que ya hace OpenLogic
Crossfades, tomas y comps, alternativas, colores, Track Stacks, Freeze, Flex Time y Pitch, Groove, Dynamics de región y Channel EQ.
**Prueba:** una tabla con cada función en Sí, En parte o No; ninguna sin mirar.

### 6. Guardar como `.logicx`
- **Si el proyecto vino de Logic:** se modifica su propio `ProjectData`. Es lo más seguro y va primero.
- **Si nació en OpenLogic:** se parte de un proyecto vacío de Logic y se añaden pistas.
- Dentro va también el proyecto completo de OpenLogic. Si Logic lo cambia después, se lee lo de Logic y se conserva lo que Logic no entiende, como los VST.
- Se guarda en un archivo nuevo y solo se sustituye el anterior si sale bien. **Nunca se escribe encima de un proyecto hecho en Logic sin dejar copia.**

**Prueba:** Logic 13 lo abre sin avisos, con el mismo mixer, regiones, notas y automatización.

**Estado (29-12-2026):** *File ▸ Export ▸ Logic Project…* (y `export_logic` en el servidor MCP) escribe siempre un proyecto nuevo y nunca encima de otro. *Paper Moons*, nacido en OpenLogic, abre en Logic 13 sin avisos. Tres diferencias con lo planeado:
- Se escribe siempre desde el proyecto vacío, también si vino de Logic: **lo que OpenLogic no entiende no vuelve** (Flex, tomas, Live Loops, ajustes propios de región). El original no se toca, y su `ProjectData` sigue copiado en la carpeta `logic`.
- No lleva dentro el proyecto de OpenLogic, así que un `.logicx` no sustituye al guardado normal.
- Un plug-in sin AU conocido no se escribe; se avisa con su nombre.

### 7. Ida y vuelta
Logic → OpenLogic → Logic, y al revés, sin tocar nada y tocando una cosa.
**Prueba:** solo cambia lo que se tocó. Cuando se cumpla, `.logicx` pasa a ser el formato de *Save*; hasta entonces es una opción aparte.

## Riesgos
- **El formato no es público** y cambia con cada versión. Se apunta a Logic 13; una versión no conocida se abre con aviso y no se sobrescribe.
- **Flex Pitch y los Session Players** son lo menos conocido. Pueden quedarse en conservar sin editar.
- **La suma del audio** no será idéntica aunque coincidan los números: son motores distintos.
- **El emulador** sirve para saber si Logic abre el archivo y qué valores muestra, no para juzgar el sonido.

## Qué hace falta de fuera
1. Un proyecto de un Mac con **COFFEE The Pun y The God Particle**, con algún control movido, y una captura de cada ventana. Sin él no se puede hacer la fase 4 (salvo que se instalen en el emulador).
2. Permiso para descargar los datos base de LogicProFormatWriter (62 KB, MIT), solo si el proyecto vacío hecho en el emulador no basta. Fase 6.
