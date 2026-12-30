# Plan: un proyecto real de Logic en OpenLogic

Estudio del 29-12-2026, sin programar nada. Es un proyecto ajeno hecho en Logic 11.0, de 42 pistas: 8 instrumentos, un kit de batería de 24 pistas dentro de un Summing Stack y 8 pistas de voz dentro de un Folder Stack. Se importó en OpenLogic 0.6.0, sobre una copia, y se comparó con el archivo y con la imagen de la ventana que Logic guarda dentro.

Después se compararon las dos ventanas en vivo: Logic 13 y OpenLogic 0.6.0. Sin escuchar ninguno de los dos.

## Estado (30-12-2026)
Programado y compilado. Probado con el proyecto en OpenLogic con el tema Logic Pro 13, y lo exportado, abierto en Logic 13.

| | Estado |
|---|---|
| 1. Cierre al dibujar regiones | Arreglado. Reproducido con zoom sin parar, sin cerrarse |
| 2. Recortes de audio, al importar y exportar | Arreglado: las 62 regiones, en los dos programas |
| 3 y 4. Batería | Regiones en la pista principal; cada subpista toca su nota. También con el teclado, sin probar |
| 5. Varispeed | Se importa y se exporta. El Bounce de OpenLogic no lo aplica todavía |
| 6. Quick Sampler y Sampler | Suenan 25 de 32 instrumentos, con su volumen y su respuesta a la fuerza; sin filtros ni envolventes |
| 7. Channel EQ | Con sus ocho bandas, también al exportar. Uno creado en OpenLogic, **sin comprobar en Logic** |
| 8. Crossfades | 9 de 10; el otro no tiene audio de sobra. Automatización de plug-ins: Channel EQ y VST3; la de los que faltan, no |
| 9 a 13. Aspecto | Números fijos, cabecera, sangría, tinte, resumen, nombres repetidos, transposición e iconos |

**Pendiente**
- La última pista de audio de un proyecto exportado sale en Logic con el Solo tachado, y quizá sin poder grabar.
- Oír el resultado: el usuario notó algo raro al parar, con la batería aún saturada. Falta repetirlo.
- Los iconos de Logic que no existen aquí (micrófono, palmas) usan el más parecido.
- Drums queda unos 3 dB por encima de Logic: faltan los efectos que la comprimen.

## Lo que ya entra bien
- Los dos grupos y sus subpistas, en su orden. **Agrupar pistas ya existe en OpenLogic:** *Track ▸ Create Track Stack…*, `Ctrl+Shift+D`.
- Faders, pan, envíos, salidas, buses y orden de efectos: 50 de 52 canales iguales. Los otros dos tienen el volumen automatizado y su fader está donde marca la curva.
- Tempo, compás, marcador y posición de las regiones.

## Lo que falla

| # | Qué pasa | Causa | Seguro |
|---|---|---|---|
| 1 | **OpenLogic se cierra** al poco de importar o al reproducir | `is_loop_copy` (`logic_panels.cc:258`) recorre una lista de regiones ya liberada. Se llama hasta cuatro veces por segundo por cada región visible: puede pasar en cualquier proyecto, y más cuantas más regiones haya | Sí: dos volcados, el del usuario y uno provocado, en la misma instrucción |
| 2 | **Las voces suenan con otro trozo de audio:** 58 de 62 regiones | El número de recorte se lee de la mitad equivocada del dato (`logic_project_file.cc:927`: `piece >> 16`; está en los 16 bits bajos). Sale siempre el recorte 0. **Al exportar está el mismo error** (`logic_project_write.cc:874`, `piece << 16`): lo leído y lo escrito coincidían entre sí, y por eso las pruebas de ida y vuelta no lo vieron | Leer, sí: con el número bueno, las regiones encajan en su sitio. Escribir, por el código; sin ver en Logic |
| 3 | **Cada tambor recibe todas las notas del kit** | Las regiones de la pista principal se copian enteras a las 24 subpistas. En Logic, cada una solo responde a su nota. Además son 44 regiones por subpista, más de mil en total | Sí |
| 4 | La pista principal del kit no tiene regiones propias | En Logic se ven y se editan ahí, con sus notas | Sí |
| 5 | Va más lento que en Logic | El proyecto usa Varispeed: 108,5 → 111,8 BPM. OpenLogic tiene Varispeed, pero no se importa ni se avisa | Sí |
| 6 | **Las 32 pistas de instrumento están mudas** | Usan Quick Sampler (23), Retro Synth (3), ES2 (3), Sampler (2) y E-Piano (1), que no existen aquí | Sí |
| 7 | Los efectos de Logic están en gris | 53 son Channel EQ, que OpenLogic sí tiene: falta pasar sus bandas | Sí |
| 8 | Faltan 10 crossfades y 5 automatizaciones de plug-ins | Ya se avisaba | Sí |
| 9 | Pistas con el mismo nombre salen como `Main 1`, `Main 2`… | El motor no admite nombres repetidos; en Logic son todas `Main` | Sí |
| 10 | Los grupos aparecen abiertos; en Logic estaban cerrados | Se crean siempre abiertos. Falta encontrar dónde lo guarda Logic | En parte |
| 11 | Los grupos se ven distintos | Ver *Los grupos, lado a lado* | Sí |
| 12 | Las regiones transpuestas no lo dicen | Logic pone la transposición tras el nombre: `Velvetine Synth Pad (+1…`. Al importar se suma a las notas y el dato se pierde | Sí |
| 13 | Los iconos de las pistas no son los suyos | No se importan; OpenLogic los elige por el nombre o pone el de fábrica | Sí |

## Los grupos, lado a lado

| | Logic 13 | OpenLogic 0.6.0 |
|---|---|---|
| Número de pista con el grupo cerrado | No cambia: Drums es la 3 y la siguiente, la 28 | Se renumera: la siguiente pasa a ser la 4 |
| Cabecera del grupo | Flecha e icono dentro de un recuadro más claro | Flecha pequeña entre el número y el icono |
| Subpistas | Metidas hacia dentro, con un carril a la izquierda y la esquina de arriba redondeada | Casi alineadas con las demás |
| Botones del Summing Stack con regiones | M, S, R, I | M, S |
| Drums, abierto | Sus regiones, con notas, en la fila principal. Subpistas vacías | Fila principal vacía. Regiones repetidas en las 24 subpistas |
| Drums, cerrado | Sus regiones normales, con nombre y notas | Un bloque `*Drums` a rayas |
| Fondo con el grupo abierto | Tinte del color del grupo en la fila principal y en las subpistas | Tinte solo en la fila principal |
| Nombre en la fila principal | A la izquierda y también a la derecha | Solo a la izquierda |
| Vocals, cerrado (el grupo tiene asignado el morado y sus subpistas, el azul; los dos colores se importan bien) | Icono morado y resumen azul, como las subpistas; una región suelta enseña su onda. Visto solo en la imagen guardada por Logic 11: confirmar en Logic 13 | Icono y resumen morados; solo rayas |

## Datos nuevos del formato
Vistos en este archivo; los dos últimos hay que confirmarlos con proyectos de control.

| Dónde | Qué |
|---|---|
| Colocación de audio, `+0x28` u16 **bajo** | Número de recorte (`AuRg`) |
| `Envi+0x62` / `Envi+0x63` | Nota a la que responde una subpista de kit / nota que toca (Kick 1: 36 → 45) |
| `Song+0x1c4` float | Varispeed: 1,0304 = 111,8 / 108,5. Falta el encendido y el modo |

## Orden de trabajo

### 1. Arreglo urgente: 0.6.1
El cierre (1) y los recortes (2). Son tres cambios de pocas líneas, contando el de exportar. La 0.6.0 publicada tiene los tres fallos.
**Prueba:** importar este proyecto, reproducirlo entero y mover el zoom sin que se cierre; las 62 regiones de audio con el mismo principio y duración que en el archivo; `test.logicx`, que también tiene varios recortes, y los de control, otra vez. Exportar un proyecto con un audio cortado en varios trozos y abrirlo en Logic, no solo en nuestro lector.

### 2. Batería como en Logic
- a. Al importar, cada subpista recibe solo su nota, cambiada a la que toca. Corto, y ya deja la batería correcta.
- b. La pista principal de un Summing Stack con regiones propias, que tocan sus subpistas (3 y 4). Es un cambio en cómo funcionan los grupos y vale también para los que se crean aquí. Al exportar, vuelven a la principal.

**Prueba:** las mismas notas en cada tambor que en Logic; editar una región en la principal y oírla.

### 3. Aspecto y comportamiento de los grupos
Todo lo de *Los grupos, lado a lado*, más abierto o cerrado al importar, nombres repetidos, transposición e iconos (9 a 13). Lo primero, que los números no cambien al cerrar un grupo. Falta mirar cómo se crea uno con pistas elegidas.
**Prueba:** la misma captura en los dos programas.

### 4. Varispeed y crossfades
Leer el Varispeed con su encendido y su modo, con dos o tres proyectos de control; después los 10 crossfades (5 y 8).
**Prueba:** la misma duración total en los dos programas.

### 5. Que suene
- a. **Channel EQ:** pasar sus bandas al nuestro.
- b. **Quick Sampler:** los 23 sonidos del kit van dentro del `.logicx`. OpenLogic ya sabe convertir audio en un instrumento (*Convert to New Sampler Track*); se usaría lo mismo, avisando de que filtros y envolventes no son los de Logic.
- c. **Sampler:** igual, con los dos sonidos que trae el proyecto.
- d. ES2, Retro Synth, E-Piano y los demás efectos siguen en gris hasta que haya versiones propias.

**Prueba:** se oyen 25 de las 32 pistas de instrumento.
