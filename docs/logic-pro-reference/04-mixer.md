# Mixer (X integrado en la ventana principal, ⌘2 en ventana propia)

## Cabecera
Subir un nivel · Edición · Opciones · Visualización · Envíos a los faders (botón de encendido + selector) · Sencillo / **Pistas** / Todo · filtro ⋯ · canales estrechos / anchos.
- Filtro ⋯ (todos activos): Audio · Inst · Aux · Bus · Input · Output · Master/VCA · MIDI

## Filas del canal, de arriba abajo
Entrada · Efectos de audio · Envíos · Salida · Grupo · Automatización · icono · Panorámica · dB (valor y pico) · fader con medidor · M / S (Bnc en Stereo Out, D en Master) · nombre sobre el color de la pista.
La leyenda de la izquierda nombra cada fila. El canal seleccionado se aclara.
Al crear una pista con un patch que usa envíos, sus auxiliares (Bus 3, Bus 4) aparecen automáticamente en el mixer.
- Código de color de ranuras: instrumento verde, efectos y envíos activos azul; Read en verde.

## Edición
Deshacer / Rehacer / Historial / Borrar historial · Deshacer y Rehacer mezclador · Deshacer y Rehacer canales seleccionados · Borrar historial Deshacer del mezclador · Incluir pasos del mezclador en el historial del proyecto
Cortar · Copiar · Pegar · Eliminar
Seleccionar todo ⌘A · nada ⇧D · Invertir ⇧I · audio ⇧A · instrumento ⇧S · pila de suma · auxiliares ⇧F · salida ⇧O · MIDI ⇧E · mismo color ⇧C · silenciados ⇧M · mismo tipo de control de balance

## Opciones
Crear nuevo canal auxiliar ⌃N · Crear nuevo fader VCA para canales seleccionados · Crear pistas para canales seleccionados ⌃T · Crear Track Stack para canales seleccionados · Compactar pila · Enviar todos los datos MIDI del mezclador · Activar grupos ✓ ⇧G · Etiquetas E/S…

## Visualización
Ocultar leyenda · Enlazar superficies de control ✓ · Ir automáticamente a la selección ✓ · Desplazar vista a ▸
Canales de flujo de señal ✓ · Solo canales con envíos · Pistas carpeta ✓ · Otras pistas · Todas las pistas con el mismo canal/instrumento · Seguir Track Stacks ✓ · Seguir Ocultar ✓
Componentes de canal ▸ · Componentes de canal MIDI ▸ · Configurar componentes de canal… ⌥X

### Configurar componentes de canal (globo)
- Canal: Controles de dispositivos de audio ✓ · Etiqueta de tipo y número · Menú de ajustes ✓ · Medidor de reducción de ganancia ✓ · Miniatura EQ ✓ · Efectos MIDI ✓ · Entrada/instrumento ✓ · Efectos de audio ✓ · Envíos ✓ · Salida ✓ · Grupo ✓ · Automatización ✓ · Icono de pista ✓ · Potenciómetro Panorámica ✓ · VCA · Color de la pista ✓ · Track Stacks ✓ · Nombre de pista ✓ (1 línea) · Número de pista · Barras de superficie de control ✓ · Notas
- Canal MIDI: Nombre del instrumento · Programa · Banco · Asignar 1 ✓ · Asignar 2 ✓ · Asignar 3 a 5
- Miniatura EQ, efectos MIDI y menú de ajustes solo se ven si la ventana tiene altura suficiente: en la ventana flotante quedaron recortados.

## Menús de ranura
- **Automatización**: Read ✓ · Touch · Latch · Write | Automatización de grabación con pasajes MIDI | Acortar · Relativo
- **Grupo**: Abrir ajustes de grupo… · Sin grupo ✓ · Grupo 1: (nuevo)
- **Salida**: Salida estéreo ✓ · Sin salida · Salida ▸ · Bus ▸ | Balance estéreo · Balance ✓ · Control de balance biaural
- **Envío** (vacío): Panorámica independiente · Post-panorámica · Post-fader · Pre-fader (inactivos sin envío) · Sin envío ✓ · Bus ▸
- **Panorámica** (clic derecho): Balance estéreo · Balance ✓ · Control de balance biaural
- **Efecto de audio** (vacío): Sin módulo · Recientes (5) · Amps and Pedals · Delay · Distortion · Dynamics · EQ · Filter · Imaging · Metering · Modulation · Multi Effects · Pitch · Reverb · Specialized · Utility · Audio Units (cada categoría ▸)
- El clic derecho en el fondo del mixer no abre ningún menú.

## Visualización ▸ Componentes de canal
Controles de dispositivos de audio ✓ · Etiqueta de tipo y número · Menú de ajustes ✓ · Medidor de reducción de ganancia ✓ · Miniatura EQ ✓ · Efectos MIDI ✓ · Entrada/instrumento ✓ · Efectos audio ✓ · Envíos ✓ · Salida ✓ · Grupo ✓ · Automatización ✓ · Icono de pista ✓ · Potenciómetro Panorámica ✓ · VCA · Color de la pista ✓ · Track Stacks ✓ · Nombre de pista ✓ · Número de pista · Barras de superficie de control ✓ · Notas

Las filas superiores (Ajuste, Reducción de ganancia, Ecualizador, Efectos MIDI) se ocultan si la ventana es baja.

Contenido de las ranuras: [efectos de audio](05-plugins-efectos.md) · [efectos MIDI](06-efectos-midi.md) · [instrumentos](07-instrumentos.md)

## Envíos y buses: cómo se hacen
Conceptos: un **bus** es un cable interno (hay 256). Un **envío** manda una copia de la señal a un bus sin quitarla de la salida. Un **canal auxiliar (Aux)** escucha un bus como entrada. Una pista también puede usar un bus como **salida**, y entonces toda su señal va por ahí.

### 1. Envío a un efecto compartido (reverb, delay)
1. Clic en una ranura vacía de **Envíos** ▸ **Bus ▸** ▸ un bus libre (los usados indican su destino: «Bus 3 → Large Hall/3.9s Prince Hall One»). Se listan 1–32 y el resto por grupos: 33–64, 65–96, 97–128, 129–160, 161–192, 193–224, 225–256
2. Logic crea solo un canal **Aux** (aquí «Aux 3») a la derecha de los auxiliares existentes, con Entrada «Bus 1», salida estéreo, icono amarillo y fader a 0,0 dB. Si el bus ya tiene Aux, lo esperable es que lo use (visto al crear una pila de suma; no probado con un segundo envío)
3. El envío nace en silencio (-∞). Subir su potenciómetro arrastrando en vertical; **⌥clic lo pone a 0 dB**
4. Insertar el efecto en Efec. audio del Aux, con mezcla 100 % húmeda (consejo de uso, no algo que Logic imponga)
5. Repetir el paso 1 con el mismo bus en las demás pistas

### 2. Agrupar pistas por bus (submezcla)
1. Seleccionar varios canales: clic en el nombre del primero y ⇧clic en el último
2. Cambiar la **Salida** de uno («Sal») ▸ Bus ▸ bus libre: el cambio se aplica **a todos los seleccionados**
3. Se crea otro Aux («Aux 4», Entrada «Bus 2»), que recibe la suma. Ahí van el fader y los efectos del grupo

Alternativas en Opciones: Crear nuevo canal auxiliar ⌃N · Crear nuevo fader VCA para canales seleccionados · Crear Track Stack para canales seleccionados · Etiquetas E/S…

### Modos de envío
Menú del envío (flechas a la derecha del botón): bus actual ✓ · Panorámica independiente · Post-panorámica ✓ / Post-fader / Pre-fader · Sin envío · Bus ▸ · Copiar fader para enviarlo · Copiar pan. para enviarla · Envíos a los faders

| Modo | Toma la señal | Aspecto |
|---|---|---|
| **Post-panorámica** (por omisión) | después del fader y la panorámica | anillo **verde**, potenciómetro a la **derecha** |
| **Post-fader** | después del fader, antes de la panorámica | anillo **azul**, a la derecha |
| **Pre-fader** | antes del fader | anillo azul, potenciómetro a la **izquierda** del botón |
| **Panorámica independiente** (se suma a post o pre-fader) | el envío tiene su propia panorámica | anillo **amarillo** |

Al activar Panorámica independiente, Post-panorámica queda deshabilitada. «Copiar pan.» solo se habilita entonces.

**Prueba realizada** (envío a 0 dB, fader de la pista a -15,6 dB): en post-fader el pico del Aux fue **-16,1 dB**; en pre-fader, **-0,2 dB**. Pre-fader sirve para mezclas de monitor; post, para efectos que deben seguir el volumen de la pista.

### Botón de envío
- Al pasar el puntero, el nombre se convierte en encendido | flechas, con la etiqueta «Send 1 → Bus 1 → Aux 3». Clic en la zona de encendido = bypass (gris); clic en las flechas = menú
- Siempre queda una ranura delgada más bajo el último envío para añadir otro
- El doble clic en el envío no produjo un cambio visible; el inspector sí muestra su Aux de destino al lado de la pista

### Envíos a los faders
Barra del mezclador: botón de encendido + menú (No ✓ y los buses en uso). Al elegir uno, el control se pone **dorado** y los faders pasan a mostrar el nivel de ese envío:
- los canales con ese envío tienen fader **dorado**; los que no, se quedan sin fader ni panorámica
- la panorámica solo aparece si el envío es de Panorámica independiente
- los Aux, la salida estéreo y el Master conservan sus faders. Se sale con el botón de encendido

### Entrada del Aux
Menú: «Bus 1 ← 60s Shuffle Drumset 01» (dice qué lo alimenta) · Sin entrada · Entrada ▸ · Bus ▸

### Menú de Salida
Salida estéreo ✓ · Sin salida · Salida ▸ · Bus ▸ · Balance estéreo / Balance ✓ / Control de balance biaural

### Etiquetas E/S
Tabla con Canal (Input 1–8, Output 1–2, pares, buses…), Proporcionada por el driver, Usuario (etiqueta Larga y Corta) y menú Restablecer ▾. Permite que los buses tengan nombre propio.

### Para recrearlo
Pista → efectos → *toma pre* → fader → *toma post-fader* → panorámica → *toma post-pan* → salida (estéreo o bus). Cada bus suma sus entradas y alimenta a los Aux que lo escuchan. Hay que resolver ciclos y compensar la latencia de los módulos entre caminos paralelos (esto último es criterio de diseño, no observado).

### Buses y Track Stacks
Una **pila de suma** es la agrupación por bus hecha automáticamente. Al crearla (⇧⌘D) con dos pistas que ya salían por el Bus 2, Logic **reutilizó** el mismo Aux 4 como pista principal, sin crear otro bus. La **pila de carpetas** no agrupa el audio en un bus: por su descripción, controla silencio, solo y volumen.
