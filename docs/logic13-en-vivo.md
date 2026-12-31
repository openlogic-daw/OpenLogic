# Logic Pro 13 visto en vivo

Recorrido hecho el 26-12-2026 con Logic Pro 13 abierto. Todo lo que sigue **se vio en el programa**, salvo lo marcado *sin confirmar*. Capturas en `referencias/logic13-mac/`; el número entre corchetes es el de la captura. Los plug-ins van en `logic13-plugins.md` y el Flex en `flex.md`, apartado 6.

**Es un emulador** (macOS Tahoe en QEMU): sirve para ver qué hay y cómo se comporta, pero no para tomar tiempos ni fluidez. Para los tiempos sigue mandando `animaciones.md`.

Símbolos: `✓` marcado de fábrica o en ese momento · `▸` submenú · `|` línea separadora · `(–)` apagado.

## 0. Lo más importante para OpenLogic

Ordenado por lo que más se nota al trabajar. Programado el 26-12-2026.

| # | Logic | OpenLogic | Dónde |
|---|---|---|---|
| 1 | Elegir un bus libre en un envío **crea el Aux solo** | Escrito | `logic_buses.cc` |
| 2 | Lista de 256 buses numerados, `Bus 4 → Aux 4` | Escrito | `Buses::menu` |
| 3 | Post Pan, Post Fader, Pre Fader e Independent Pan | Escrito | `Buses::set_mode` |
| 4 | El envío nuevo empieza en −∞ | Ya lo hacía el motor | `InternalSend` |
| 5 | `Sends on Faders` | Escrito | `logic_mixer.cc`, `Strip::fader_send` |
| 6 | Copy Fader to Send, Copy Pan to Send | Escrito | `Strip::send_menu` |
| 7 | Dirigir la salida a un bus libre también crea el Aux | Escrito | `Buses::output_to` |
| 8 | Filtros Audio, Inst, Aux, Bus, Input, Output, Master/VCA, MIDI | Escrito. Bus e Input no filtran nada: el motor no tiene esos canales | `logic_mixer.cc` |
| 9 | Mixer ▸ Edit, Options y View | Escrito lo que el motor permite; lista de lo que falta, abajo | `logic_mixer.cc` |
| 10 | Filas Gain Reduction y MIDI FX en la leyenda | Escrito | `logic_mixer.cc` |
| 11 | Mandos anchos y estrechos | Escrito | `StripParts::set_wide` |
| 12 | Read, Touch, Latch, Write, Trim, Relative | Escrito menos **Relative**, que necesita una segunda curva en el motor | `Strip::mode_menu`, `run_trim` |
| 13 | Channel EQ de 8 bandas con espectro | **Ya estaba**: esta tabla se equivocaba | `logic_eq.cc` |
| 14 | Bounce Regions in Place con 11 opciones | Escrito. `Include Instrument Multi-Outputs` sale apagado | `logic_bounce_place.cc` |

### Probado en el programa (27-12-2026)
**Funciona, visto:** elegir Bus 3 crea Aux 3; `Bus 3 → Aux 3`; salida a Bus 5 crea Aux 5; el sonido llega al Aux; menú del envío entero, con Pre Fader, Independent Pan y Copy Fader to Send; Sends on Faders; filtro Inst; tiras anchas; menús Edit, Options y View; Trim (sube solo el tramo tocado); Bounce Regions in Place; barra de Smart Tempo con //2; Separate MIDI Events by Note Pitch; Count-in de 1 compás; guardar y reabrir con Independent Pan.

**Escrito sin probar uno a uno:** los otros siete filtros, Copy Pan to Send, Paste Sends Only, Group, Bounce con Selected Track, One File per Region, Normalize y cola, Apply Changes, y la mayoría de órdenes de Edit ▸, Track, Navigate, Mix y Select del Piano Roll.

**Falta:** Mixer Undo · I/O Labels · Long Faders, Notes y Configure Components · atajos `⇧A`, `⇧S`… del Mixer · Cut del Mixer · Similar Regions · opciones de Play y Stop · Auto Set Locators · Alignment Guides · modos nuevos del LCD · filtros de la lista Event · Tempo Variable en Smart Tempo · Binaural Panner · buscador en los menús.

## 1. Barra de menús

Vidrio Tahoe. Varias órdenes llevan icono. Si el menú no cabe, sale una flecha al final.

### Logic Pro
About Logic Pro · Learn About Apple Creator Studio… · Learn About Logic Remote… |
- **Settings ▸** General, Audio, Recording, MIDI, Score, Movie, Automation, Control Surfaces, View, My Info | Reset All Settings Except Key Command Assignments… | Plug-in Manager…, Chord Grid Library…
- **Control Surfaces ▸** Learn Assignment for "…" `⌘L`, Controller Assignments… | Setup…, Settings… | Rebuild Defaults, Bypass All Control Surfaces
- **Key Commands ▸** Presets ▸, Edit Assignments… `⌥K`

| Sound Library… | Provide Logic Pro Feedback | Services ▸ | Hide `⌘H`, Hide Others `⌥⌘H`, Show All | Quit `⌘Q`

### File
New `⇧⌘N` · New from Template… `⌘N` · Open… `⌘O` · Open Recent ▸ | Close `⌘W` · Close Project `⌥⌘W` · Save `⌘S` · Save As… `⇧⌘S` · Save A Copy As… · Save as Template… · Revert to ▸ |
- **Project Alternatives ▸** New Alternative…, Edit Alternatives…, Export Alternative as Project… | ✓ Untitled
- **Project Management ▸** Clean Up…, Consolidate…, Rename…, Show in Finder…
- **Project Settings ▸** General, Audio, Recording, Smart Tempo, MIDI, Score, Movie, Synchronization, Metronome, Tuning, Assets | Import Project Settings…

| Page Setup… · Print `⌘P` |
- **Movie ▸** Open Movie… `⌥⌘O`, Remove Movie | Show in Finder, Move Movie Files out of Project… | Import Audio from Movie, Export Audio to Movie…
- **Import ▸** Logic Projects…, Live Loops Grid…, Audio File… `⇧⌘I`, MIDI File…, MusicXML… | Final Cut Pro XML…, AAF…, Create Project from ADM BWF…, Other… `⌘I`
- **Export ▸** Add to Browser… | Regions as Audio Files…, Audio Files As… | Selection as Audio File…, Selection as MIDI File… `⌥⌘E`, Selected Track(s) as MainStage Patch…, …Set… | 1 Track as Audio File…, All Tracks as Audio Files… `⇧⌘E`, All MIDI Tracks as MIDI File… | Project as AAF File…, Project to Final Cut Pro XML…, Project as Spatial Audio…
- **Bounce ▸** Regions in Place… `⌃B`, Track in Place… `⌃⌘B`, And Replace All Tracks… | Project or Section… `⌘B`
- **Share ▸** Song to Music…, Song to Voice Memos… | AirDrop…, Mail… | Project to GarageBand for iOS…

### Edit
Undo *acción* `⌘Z` · Can't Redo `⇧⌘Z` · Undo History… `⌃⌥⌘Z` · Delete Undo History | Cut · Copy · Paste · Paste Replace `⇧⌘V` · Paste at Original Position · Delete · Delete and Move · Copy Cycle to Live Loops Scene (con una región elegida: *Copy Region Selection to Live Loops Scene*)
- **Select ▸** All `⌘A`, All Following `⇧F`, All Following of Same Track `⌃⇧F`, All Inside Locators `⇧L` | Muted Regions `⇧M`, Overlapped `⇧O`, Same-Colored `⇧C` | Empty Regions, SMPTE-Locked Regions, Similar `⇧S`, Equal `⇧E` | Next/Previous Region `▶` `◀` | Deselect All `⇧D`, Deselect Global Tracks, Deselect Outside Locators, Invert Selection `⇧I`
- **Select Tracks ▸** All, Unused, Muted, Soloed, Frozen, Same-Colored, Instrument, MIDI, Audio, Aux, Sub/VCA, Summing Stack, Folder Stack, Folder

| Show Flex Pitch/Time `F` |
- **Repeat ▸** Once `⌘R`, Multiple…
- **Length ▸** Double, Halve, Change…
- **Split ▸** Regions at Playhead `⌘T`, Regions at Locators `⌥⌘T`
- **Bounce or Join ▸** Bounce Regions in Place… `⌃B`, Join `⌘J`, Join per Tracks `J`
- **Move ▸** To Playhead `;`, To Recorded Position, To Beat, First Transient to Nearest Beat, To Focused Track `⌃⇧T` | Shuffle Left `⌥[`, Right `⌥]` | Nudge Left/Right `⌥◀▶`, Slip Left/Right `⌃⌥◀▶`, Rotate Left/Right `⌃⌥⌘◀▶`
- **Trim ▸** Remove Overlaps `\`, Fill within Locators `⌥\`, Crop Outside Locators `⌘\` | Region Start to Previous Region, to Previous Transient `⌃⇧[`, to Next Transient `⌃⇧]` | Region End to Next Region `⇧\`, to Previous Transient, to Next Transient
- **Convert ▸** Loops to Regions `⌃L`, MIDI Loops to Aliases, Repetitions to Loops | To MIDI Region `⌃⌥⌘M`, To Session Player Region, Separate by Kit Piece | Audio Regions to New Regions `⌥⌘R`, Audio Regions to New Audio Files `⌥⌘F`
- **Time Stretch ▸** Region Length to Locators `⌥⌘L`, to Nearest Bar `⌥⌘B`, Time Stretching Algorithm ▸ (contenido sin ver)

| Copy MIDI Events… |
- **Delete MIDI Events ▸** Duplicates `⌥D`, Inside Locators, Outside Locators, Outside Region Boundaries, Unselected Within Selection
- **Separate MIDI Events ▸** by Note Pitch, by MIDI Channel, by Articulation
- **Cut/Insert Time ▸** Cut Section Between Locators `⌃⌘X`, Copy Section, Insert Section at Playhead `⌃⌘V`, Insert Silence at Locators `⌃⌘I`, Repeat Section Between Locators `⌃⌘R`, Copy Scene to Playhead, Insert Scene at Playhead
- **Tempo ▸** Apply Region Tempo to Project Tempo…, Apply Project Tempo to Region and Downbeat | Write Project Tempo to Audio Files, Remove Tempo Information | Create Smart Tempo Multitrack Set | Adjust Tempo using Region Length and Locators | Show Beat Mapping Track, Show Tempo List `⌥⇧T`, Tempo Operations…, Tempo Interpreter…

| Open in External Sample Editor `⇧W` · Open Smart Tempo Editor

**El menú cambia con el panel enfocado.** Con el Audio Track Editor delante es más corto y termina en *Analyze Audio for Flex Editing*, *Create MIDI Track from Flex Pitch Data* | *Open in External Sample Editor*.

### Track
New Tracks… `⌥⌘N` · New Audio Track `⌥⌘A` · New Software Instrument Track `⌥⌘S` · New Session Player SI Track… `⌥⌘P` · New External MIDI Track `⌥⌘X`
- **Other ▸** Duplicate Settings `⌘D`, Duplicate Settings and Content `⌥⇧⌘D`, With Next Channel `⌃↩`, With Same Channel `⌃⇧↩` | For Overlapped Regions, For Selected Regions

Rename Track `⇧↩` | Delete Track `⌘⌫` · Delete Unused Tracks `⇧⌘⌫` | Create Track Stack… `⇧⌘D` · Flatten Stack `⇧⌘U` · Convert Folder Stack to Summing Stack |
- **Global Tracks ▸** Show Global Tracks `G`, Configure… `⌥G`, Show Single Global Track `⌃⌥⌘G` | Show Arrangement `⇧⌘A`, Marker `⇧⌘K`, Movie `⇧⌘O`, Signature, Chord `⇧⌘C`, Tempo `⇧⌘T`, Beat Mapping `⇧⌘B`

Show Track Alternatives · Show Output Track `⇧⌘M` | Replace or Double Drum Track… `⌃D` · Convert Regions to New Sampler Track… `⌃E` | Search and Select Track… `⌃⌘T` · Hide Selected Track `⌃H` · Hide Unselected Tracks · Unhide All `⌃⇧H` · Toggle Hide View `H` |
- **Sort Tracks by ▸** MIDI Channel, Audio Channel, Output Channel, Instrument Name, Track Name, Used/Unused, Creation Date

Assign Track Color… · Assign Track Icon… · Configure Track Header… `⌥T`

### Navigate
- **Go To ▸** Position… `/` | Left Locator, Right Locator | Selection Start, Selection End | Next Marker, Previous Marker, Marker Number… `⌥/`

Scroll to Selection `⇧'` · Set Locators by Selection and Enable Cycle `⌘U` · Set Rounded Locators… `U` | Move Locators Forward `⇧⌘.` / Backwards `⇧⌘,` by Cycle Length | Create Marker `⌥'` ·
- **Other ▸** Create Marker for Region Selection `⌥⇧'`, Create Without Rounding `⌃⌥'` | Import, Export, Remove Marker from Audio File | Create/Remove Movie Scene Cut Markers ▸

Rename Marker `⇧'` · Delete Marker at Playhead `⌥⌫` | Open Marker List · Open Marker Text |
- **Play Button Options ▸** ✓ Marquee, ✓ Cycle Start, Selected Region, Last Locate Position
- **Stop Button Options ▸** ✓ Stop, Stop and Go to Left Locator, Stop and Go to Last Locate Position | si está parado: ✓ Jump between Marquee-, ✓ Cycle-, Selected Region-, Last Locate Position and Project Start
- **Auto Set Locators ▸** By Marquee ✓, By Region ✓, By Marker/Chord, By Note Selection | Enable Auto Set Locators

### Record
- **Count-in ▸** None, ✓ 1 Bar … 6 Bars | 1/4 … 9/4

Metronome Settings… | ✓ Use Musical Grid · ✓ Allow Quick Punch-In · ✓ Auto Input Monitoring · Low Latency Monitoring Mode |
- **Record Button Options ▸** ✓ Record, Record/Record Toggle, Record/Record Repeat
- **Overlapping MIDI Recordings ▸** *Cycle Off:* Create Take Folder, ✓ Merge, Overlap, Overlap/Merge Selected Regions, Create Track, Create Track Alternative · *Cycle On:* Create Take Folder, ✓ Merge, Merge Current Recording Only…
- **Overlapping Audio Recordings ▸** *Cycle Off:* ✓ Create Take Folder, Create New Track, Create Track Alternative · *Cycle On:* ✓ Create Take Folder, Create Tracks And Mute, Create Track Alternatives

Recording Settings…

### Mix
Show Automation `A` ·
- **Create Track Automation ▸** 1 Point `⌃⇧⌘1` y 2 Points `⌃⇧⌘2` at Region Borders | lo mismo para Volume, Pan, Sends y para el parámetro visible | Create Volume Fade-Out on Main Output
- **Convert Automation ▸** (contenido sin anotar)
- **Delete Automation ▸** Visible `⌃⌘⌫`, All `⌃⇧⌘⌫`, Orphaned, Redundant Points `⌃⌫`, All Track Automation

| **Move Track Automation with Regions ▸** Never, Always, ✓ Ask · Enable Automation Quick Access `⌃⌥⌘A` · Autoselect Automation Parameter in Read Mode · Automation Settings… | Group Settings `⌥⇧G` · ✓ Groups Active `⇧G` · Create Group `⌃⌘G` · I/O Labels… · I/O Assignments… · Pre-Fader Metering | Search and Add Plug-in… `⌃⌘P` · Mastering Assistant… | Dolby Atmos…

### View
Hide Browser `B` · Show Inspector `I` | Mixer `X` · Smart Controls `Y` · Editor `E` | List Editors `D` · Note Pads `⌃⇧P` · Project Files `O` | Hide Control Bar · Customize Control Bar and Display… | Show Toolbar `⌃⌥⌘T` · Customize Toolbar… | Show Movie Window · Show Colors `⌥C` | Enter Full Screen `⌃⌘F`

### Window
Órdenes normales de macOS, Remove Window from Set, Cycle Through Windows, Bring All to Front | Open Main Window `⌘1` · Mixer `⌘2` · Smart Controls · Piano Roll `⌘4` · Score `⌘5` · Step Sequencer `⌘3` · Step Editor · Audio Track Editor · Audio File Editor `⌘6` · Smart Tempo Editor | Event List `⌘7` · Signature List · Project Audio `⌘8` | MIDI Transform `⌘9` | Transport Float · Event Float `⌥E` · Region Inspector Float `⌥⇧R` | Play Surface `⌘K` · Musical Typing · Step Input Keyboard `⌥⌘K` | Hide All Plug-in Windows `V` | lista de ventanas

### 1 (screensets) y Help
- **1:** ✓ Screenset 1 `1` | Duplicate…, Rename… | Delete | Lock, Revert to Saved
- **Help:** Search, Quick Help, Quick Help appears as ▸ | ayuda de Logic Pro, Instruments, Effects, Control Surfaces Support | What's New, Release Notes | Support, on the Web, Discussions, Create Support Profile…

### Comparación
No se ha comparado orden por orden con `logic_menu.cc`. Lo que ya se sabe que falta está en `pendientes.md`; esta lista sirve para completarla.

### Project Settings, a 1080p [69–75]
Ventana aparte, de 1049 px de ancho; el alto cambia con la pestaña (General 353, Recording 513, MIDI 384, Movie 329, Synchronization 437, Metronome 570, Assets 325). Fondo `#1e1e1e`, línea `#343434`, azul `#067dff`, filas de 22 px. Título con el icono de documento.
- **Assets**, de fábrica: *Copy audio files into project* apagado y *Convert audio file sample rate when importing* en gris. Por eso un audio entra al instante.
- *Settings* no está en File: está en el menú Logic Pro [76].
- Sin capturas: Audio, Smart Tempo, Score, Tuning y las subpestañas General, Chase y Clip Length de MIDI.

## 2. Tracks

### Menús propios
- **Edit:** el mismo que el global. Aquí los submenús **siempre se pueden abrir**, aunque sus órdenes estén apagadas; en la barra global, sin selección, se apaga el submenú entero.
- **Functions:** Create MIDI Region, Create Pattern Region, Create Session Player Region | Rename `⇧N`, Name Regions by Track Name `⌥⇧N`, Name Track by Region `⌥⇧⌘N`, Color Regions by Track Color `⌥⇧C`, Color Track by Region `⌥⇧⌘C` | Selection-Based Processing… `⌥⇧P`, …Again `⌃⌥P`, Remove Silence from Audio Region… `⌃X`, Normalize Region Gain… `⌃⌥G`, …Again `⌃G`, Apply Default Crossfade `⌃⌥X`, Apply Last Edited Fade Again `⌥⇧X`, Remove Fades, Fade-In, Crossfade, Fade-Out, Show Audio File in Finder `⇧⌘R` |
  - *MIDI Region Parameters ▸* Apply Quantization Permanently `⌃Q`, Apply All Parameters Permanently `⌃N`, All except Channel, All except Channel and Delay
  - *MIDI Transform ▸* Fixed Velocity, Random Pitch, Random Velocity, Random Pitch/Velocity/Length, Crescendo, Scale 14bit PitchBd, Double Speed, Half Speed, Humanize, Reverse Position, Reverse Pitch, Transposition, Exponential Velocity, Velocity Limiter, Fixed Note Length, Maximum, Minimum, Quantize Note Length
  - *Region Alias ▸* Make, Re-Assign, Convert Alias to a Copy `⌃A` | Select Original, Select Aliases `⌥⇧A` | Select Orphan Aliases, Delete Orphan Aliases
  - Insert Instrument MIDI settings as Events | Lock/Unlock SMPTE Position | *Folder ▸* Pack Folder `⌃⇧F`, Pack Take Folder `⌃⌥⇧F` | Unpack to New Tracks `⌃⇧⌘U`, to Existing Tracks `⌃⌘U`
- **View:** Link ▸, Zoom Focused Track `⌃Z`, Reset Individual Track Zoom `⌥⌘⌫` | *Live Loops:* ✓ Try to Keep Cells Squared When Zooming, Show Start Positions as Offset, Show Length as Position, Position and Length Resolution ▸ | *Tracks:* Secondary Ruler `⌃⌥⇧R`, Marquee Ruler, ✓ Grid Lines, Marker Lines, Scroll in Play | *Regions:* ✓ Chords, Show Creation Date, Show Last Modification Date
- **Clic derecho en vacío:** Add Audio File… `⇧⌘I`, Create MIDI Region, Create Pattern Region | Paste, Paste Replace, Paste at Original Position | Select All, Select All Inside Locators | Select Empty Regions, Overlapped Regions, Muted Regions | Scroll in Play

### Herramientas
Pointer, Pencil, Eraser, Text, Scissors, Join, Solo, Mute, Zoom, Fade, Automation Select, Automation Curve, Marquee, Flex, Gain, Slip, Rotate. La segunda, de fábrica, es Marquee.

### Snap y Drag
- **Snap:** Snap to Grid `⌘G` | ✓ Smart, Bar, Beat, Division, Ticks, Frames, Quarter Frames, Samples | ✓ Snap Regions to Absolute Value, Relative Value | Snap Flexed Audio Regions by First Downbeat, Snap Quick Swipe Comping, Snap Edits to Zero Crossings `⌃0` | Snap Automation ▸, Automation Snap Offset… | Alignment Guides `⌥⌘G`. Apagado dice `Off` y el botón queda gris.
- **Drag:** Overlap, ✓ No Overlap, X-Fade, Shuffle R, Shuffle L.
- Si la barra es estrecha, Snap y Drag se pliegan en `…`; al abrir List Editors todo se junta antes de llegar a eso [44].

### Barra de control y LCD
- **LCD:** ✓ Beats & Project, Beats & Project (Large), Beats & Time, Beats & Time (Large), Beats, Time, Custom | Open Giant Beats Display, Open Giant Time Display | Use SMPTE View Offset | Customize Control Bar and Display…, Apply Defaults, Save As Defaults
- **Tempo:** ✓ KEEP – Keep Project Tempo, ADAPT – Adapt Project Tempo, AUTO – Automatic Mode | Smart Tempo Project Settings…
- **Compás:** 3/4, 4/4, 5/4, 6/8, 7/8, 12/8 | Custom… · **Tonalidad:** primero las mayores, luego las menores
- **Metrónomo, clic derecho:** ✓ Simple Mode | Click While Recording, ✓ …only During Count-In, Click While Playing | Metronome Settings… | Customize…, Apply Defaults, Save As Defaults
- Parado y con el cabezal lejos del inicio, el botón Stop **se convierte en «ir al inicio»**.
- Grabando, el cabezal y las etiquetas del LCD pasan a rojo; Play queda verde.
- El panel con el foco lleva una línea azul fina alrededor.

### Automatización a la vista [51]
Con `A`, cada cabecera cambia: Pan y el botón Flex desaparecen; sale el botón azul **Track** en su lugar, y debajo una fila con el modo (`Read` verde), el parámetro (`Volume` amarillo) y el valor (`+0,0 dB` amarillo), con una flecha `>` para ver más carriles. Flex se apaga mientras tanto. Las regiones se oscurecen, sus notas u ondas pierden contraste, y una línea fina muestra el valor en todo el carril. En una pila el parámetro es *Display…* en verde y no hay valor.

### Create New Track [50]
Hoja centrada con el fondo oscurecido y cuatro tarjetas: **MIDI** (Software Instrument, External MIDI), **Pattern** (Software Instrument, External MIDI), **Session Player** (Drummer, Bass Player, Keyboard Player) y **Audio** (Mic or Line, Guitar or Bass). La elegida lleva borde y botón de su color. Abajo: Details (plegado), Number of tracks to create, `?`, Cancel, Create. Escape cierra sin crear.

*OpenLogic:* coincide en tarjetas, textos y opciones (`logic_create.cc`).

## 3. Mixer [01, 02]

El panel y la ventana son iguales. Los valores salen con coma decimal porque el Mac está así configurado; OpenLogic usa punto por decisión propia.

### Barra
Edit, Options, View · **Sends on Faders:** encendido y menú · Single / Tracks / All · filtros Audio, Inst, Aux, Bus, Input, Output, Master/VCA, MIDI · tiras estrechas o anchas. En `Single` los filtros se apagan y se ve el canal con todo su camino: canal → Aux de sus envíos → salida.

Tiras a la izquierda y **ancladas abajo**: si no caben, se recortan por arriba. Anchas llevan el nombre entero del plug-in; estrechas, abreviado: `Chan EQ`, `Multipr`, `Limit`, `AdLimit`, `Single EQ`, `Amp`.

### Filas, de arriba abajo
Audio Device (ganancia: valor y perilla azul), Setting, Gain Reduction, EQ, MIDI FX, Input, Audio FX, Sends, Output, Group, Automation, Track Icon, Pan, dB, fader y medidor, `R I` o `Bnc`, Mute/Solo, flecha de la pila, Name.

- **Master:** Read en blanco, botones `M` y `D` (Dim).
- **Stereo Out:** ranura `Mastering` y el nombre del patch.
- **En el Inspector** no hay leyenda: las ranuras vacías llevan su nombre en gris.

### Menús del Mixer
- **Edit:** Undo, Redo, Undo History | Mixer Undo, Mixer Redo, Undo/Redo selected Channel Strips, Delete Mixer Undo History, Include Mixer Undo Steps in Project Undo History | Cut, Copy, Paste, Delete | Select All, Deselect All, Invert, Select Audio `⇧A`, Instrument `⇧S`, Summing Stack, Auxiliary `⇧F`, Output `⇧O`, MIDI `⇧E` Channel Strips | Same-Colored `⇧C`, Muted `⇧M`, Same Panner Type
- **Options:** Create New Auxiliary Channel Strip `⌃N`, Create New VCA for Selected Channel Strips, Create Tracks for Selected Channel Strips `⌃T`, Create Track Stack for Selected…, Flatten Stack, Send All MIDI Mixer Data | ✓ Enable Groups, I/O Labels…
- **View:** Hide Legend `⌥⇧I`, ✓ Link Control Surfaces, ✓ Autoscroll to Selection, Scroll To ▸ (Audio, Instruments, Auxiliaries, Buses, Inputs, Outputs, Master/VCA, MIDI Instruments) | ✓ Signal Flow Channel Strips, Channels with Sends only, ✓ Folder Tracks, Other Tracks, All Tracks with Same Channel Strip/Instrument, ✓ Follow Track Stacks, ✓ Follow Hide | Long Faders `⌃⇧L`
  - *Channel Strip Components ▸* ✓ Audio Device Controls, Type and Number Label, ✓ Setting Menu, ✓ Gain Reduction Meter, ✓ EQ Thumbnail | ✓ MIDI Effects, ✓ Input/Instrument, ✓ Audio Effects, ✓ Sends, ✓ Output | ✓ Group `⌃⇧G`, ✓ Automation, ✓ Track Icon `⌃⇧I`, ✓ Pan Knob, VCA `⌃⇧V` | ✓ Track Color, ✓ Track Stacks, ✓ Track Name, Track Number `⌃⇧X`, ✓ Control Surface Bars, Notes `⌃⇧N`
  - MIDI Channel Strip Components ▸, Configure Channel Strip Components… `⌥X`

*OpenLogic:* rehechos el 26-12-2026 con estos nombres; lo que falta está en el apartado 0.

### Menús de cada ranura
| Ranura | Contenido |
|---|---|
| Setting | Next/Previous Channel Strip Setting `⇧]` `⇧[` · Copy `⌥⌘C`, Paste `⌥⌘V`, Paste Plug-ins Only, Paste Sends Only · Bypass All Effect Plug-ins, Remove Bypassed Plug-ins, Remove Empty Insert Slots, Remove All Effect Plug-ins, Remove Bypassed Sends, Remove All Sends, Reset Channel Strip · Save Channel Strip Setting as…, Save as Performance… · Delete Channel Strip Setting |
| MIDI FX [48] | Search · Arpeggiator, Chord Trigger, Modifier, Modulator, Note Repeater, Randomizer, Scripter, Transposer, Velocity Processor · Record MIDI to Track Here |
| Input de audio | Search · ✓ Input 1 · No Input · Input ▸, Bus ▸ |
| Input de un Aux | Search · ✓ `Bus 4 ← Basic Vocals` · No Input · Input ▸, – Bus ▸ |
| Audio FX [47] | Search · el actual ▸ · No Plug-in · **Recent** (cinco últimos) · categorías, la actual con `–` · Audio Units ▸. Cada plug-in abre otro submenú con el formato (Stereo, Dual Mono…) |
| Output | Search · ✓ Stereo Output · No Output · Output ▸, Bus ▸ · mono: ✓ Pan, Binaural Panner; estéreo: Stereo Pan, ✓ Balance, Binaural Panner |
| Group | Open Group Settings… · ✓ No Group · Group 1: (new) |
| Automation | ✓ Read, Touch, Latch, Write · ✓ Record Automation with Audio Regions · Trim, Relative |
| Clic derecho en la tira | Create New VCA, Assign Channel Strip Color… · Channel Strip Components ▸, Configure…, Store as User Default |

El menú de instrumento está en `logic13-plugins.md`.

### Comportamiento
- **Ranura con plug-in, al pasar:** izquierda encender, centro abrir (deslizadores), derecha `⇅` para cambiarlo. El clic derecho también abre su ventana.
- **Cambiar de plug-in** cambia la ventana en el mismo sitio, sin cerrarla.
- El triángulo azul de una ranura señala la que está enlazada al Browser.
- **Solo** (`S` ámbar) [08]: la `M` de los demás parpadea, **menos la del Aux que recibe envío de la pista en solo**, Stereo Out y Master.
- **Mute:** `M` azul turquesa.
- **Pan:** al arrastrar, el valor (`+13`) sale dentro de la perilla y un arco verde muestra el recorrido.
- **Fader:** su valor en la casilla izquierda; el pico, en la derecha: verde, amarillo cerca de 0.
- **Drum Machine:** la flecha despliega la pila [07]. Las hijas envían a Bus 1 y Bus 2 (Aux *Reverb* y *Delay*) y salen a Bus 3; el canal de la pila lleva Drum Machine Designer.
- `All` enseña además Preview, Click (Klopfgeist) y los Aux internos.

## 4. Buses y envíos [03–06]

### Crear
1. Clic en la ranura de envío vacía. Menú: Search | Independent Pan (–) | Post Pan (–), Post Fader (–), Pre Fader (–) | ✓ No Send | **Bus ▸**, **Output ▸**.
2. **Bus ▸** [03]: 256 buses. Los que usa una pila van dentro de un submenú con el nombre de la pila (`Drum Machine ▸`); siguen Bus 4 … Bus 32 y luego tramos 33–64 … 225–256. Los usados dicen adónde van: `Bus 4 → Aux 4`.
3. Elegir uno libre **crea solo su Aux** [04]: nombre `Aux 4`, entrada estéreo Bus 4, salida Stereo Out, color amarillo oliva e icono de perilla. Se coloca tras las pistas y antes de Stereo Out.
4. El envío nace en **−∞** y en **Post Pan**.
5. Debajo sale media ranura fina para el siguiente, en todas las tiras a la vez: la zona de envíos crece hacia arriba.

**Dirigir la salida** de una pista a un bus libre hace lo mismo: Bus 5 crea Aux 5.

Renombrar el Aux no cambia la ranura de envío: sigue diciendo `Bus 4`.

### La ranura
| Estado | Aspecto |
|---|---|
| Normal | Azul, `Bus 4`, y la perilla a la derecha |
| Al pasar | Encendido a la izquierda y `⇅` |
| Arrastrando la perilla | La ranura muestra el valor (`-28,8`) en vez del nombre, y un arco |
| Apagado | Gris |
| Post Pan | Arco verde |
| Post Fader | Arco azul (*color visto en pequeño, sin confirmar*) |
| Pre Fader | Arco azul (*sin confirmar*) y **perilla a la izquierda** |
| Independent Pan | Arco amarillo |

### Menú de un envío en uso [05]
Search | ✓ `Bus 4 → Aux 4` | Independent Pan | ✓ Post Pan, Post Fader, Pre Fader | No Send | – Bus ▸, Output ▸ | Copy Fader to Send, Copy Pan to Send (–, hace falta Independent Pan)

### Sends on Faders [06]
- El menú lista `Off` y los buses en uso: `Bus 4 → Aux 4`.
- Encendido: el botón y la ranura elegida se vuelven **amarillos**.
- El fader pasa a ser el nivel del envío, amarillo translúcido, y la casilla de dB también.
- Las pistas **sin ese envío pierden el fader y el pan**.
- La pista con envío solo muestra pan si tiene Independent Pan.
- Aux, Stereo Out y Master no cambian.
- El botón de encendido vuelve a `Off`.

### Cómo está en OpenLogic
Igual que aquí desde el 26-12-2026 (`logic_buses.cc`, `Strip::send_menu`). Por dentro un bus es el Aux que lo escucha: el canal recuerda su número, así que un «bus sin Aux» no existe.

## 5. Paneles

- **Smart Controls** [43]: botón de inspector, Track / Master `⇅`, Compare; pestañas Controls y EQ. Sin plug-in: *Insert a plug-in on the track's channel strip to use Smart Controls. You can refine screen control mappings in the Smart Controls inspector.*
- **List Editors** [44]: pestañas Event, Marker, Tempo, Signature. En Event, botones azules Notes, Progr. Change, Pitch Bend, Controller, Aftertouch, Poly Aftertouch, Syst. Exclusive, y Additional Info apagado; fila `+` Notes `⇅`, Quantize Off, `Q`; columnas L, M, Position, Name, Trk, Length; pie `3 Events`.
- **Note Pads** [49]: pestañas **Project** y **Track**; botones `Aa` y un segundo, apagado; **Edit** a la derecha. Al pulsarlo mientras List Editors está abierto, la primera vez solo se cerró este.
- **Live Loops** [45, 46]: Live Loops y Tracks son **dos conmutadores independientes**; con los dos encendidos la vista se parte. Celdas, escenas 1–8 con `^` abajo, Stop a la derecha, Quantize Start: 1 Bar. Inspector: Cell Defaults (General, Quantize, Play, Record).
- **Region inspector** de audio: General, Quantize (Quantize Off, Q-Swing 50 %, More), Fades, Details.
- **Track inspector:** Color, Icon, Freeze Mode, Flex Mode y los parámetros del modo. En instrumentos: Default Region Type, MIDI Input, Internal MIDI In, MIDI In Channel, MIDI Out Channel, Delay, More.

## 6. Editores

### Audio File [40]
Menús Audio File, Edit, Functions, View. Botón naranja de transitorios con `−` y `+`, nombre del `.wav`, altavoz, ciclo, volumen, posición y longitud en muestras. Vista general arriba, regla en muestras, **líneas naranjas discontinuas** en los transitorios y filas `Region` y `S. Loop`. Segunda herramienta: lápiz.

### Smart Tempo [41]
Edit, View, botón naranja, nombre, **Apply Changes**, BAR BEAT 1.1., TEMPO 120.0, x2 //2, SIGNATURE 4/4, Tempo: Constant `⇅`, metrónomo, volumen, altavoz, ciclo. Onda verde con vista general.

*OpenLogic:* esa barra desde el 26-12-2026. Tempo solo admite Constant.

### Piano Roll
- Pestañas según la región. MIDI: Piano Roll, Score, Smart Tempo. Patrón: Step Sequencer, Session Player.
- **Herramientas:** Pointer, Pencil, Eraser, Finger, Scissors, Join, Mute, Quantize, Velocity, Zoom, Automation Select, Automation Curve, Brush. Segunda: Pencil. El menú se abre hacia arriba si no cabe.
- **Edit:** Select ▸, Repeat ▸, Length ▸, Split ▸, Join Notes `⌘J`, Move ▸, Trim ▸, Transpose ▸, Copy/Delete MIDI Events.
  - *Select* añade Same Note Name `⇧S`, Pitch `⇧E`, MIDI Channel `⇧H`, Subposition `⇧P`, Articulation `⇧A`, Highest `⇧▲`, Lowest `⇧▼`, Next/Previous Event.
  - *Trim:* Remove Overlaps to Selected, to Following Notes `\`, to Repeated (8 Ticks Gap) | Note Start to Playhead `⌘[`, Note End to Playhead `⌘]` | Note End to Selected Notes (8 Ticks Gap, 4 Ticks Overlap), to Following Notes (8 Ticks Gap `⇧\`, 4 Ticks Overlap)
- **Functions:** Time Handles `⌃T` | Quantize Notes `Q`, Dequantize, Include Non-Note MIDI Events | Mute Notes `⌃M`, Convert Sustain Pedal to Note Length, Set MIDI Channel to Voice Number, Insert Instrument MIDI settings as Events | MIDI Transform ▸ | Lock/Unlock SMPTE
- **View:** ✓ Link | One Track, ✓ Selected Regions | Hide Local Inspector `⌥⇧I`, Drum Names, Note Labels | ✓ Region Transpose, Set Note Color ▸, Scroll in Play | Secondary Ruler, Show Global Tracks, Configure…, Protect Buttons
- **Lápiz:** la nota nueva hereda la longitud de la anterior; seguir arrastrando la alarga; suena al crearla y su tecla se pone azul. La región crece sola.
- Con varias notas elegidas dice el acorde: `4 Notes (Amadd 11)`.

### Automation/MIDI y Collapse Mode (28-12-2026) [87, 88, 89]
Del video del usuario y probado en su Logic. El carril va bajo las notas y su borde de arriba cambia la altura.

- **Panel:** encendido (Bypass de toda la automatización: la línea queda gris), `Region`/`Track`, flecha (pasa al siguiente parámetro **usado**) y menú de parámetro. En Track, además, deslizador y valor.
- **Menú:** Display Off, Bypass | *Automation:* Smart Controls ▸, Volume, Main ▸, `1 Alchemy` ▸ | *MIDI:* MIDI Channel ▸ (Any, 1–16), MIDI Volume, MIDI Pan, Modulation, Expression, Sustain, MIDI Control 0-63 ▸, 64-127 ▸, Note Velocity, Pitch Bend, Aftertouch, Program Change | *Used:* `Ch. 1: 7 = MIDI Volume`… Si lo elegido no se usa aún, sale el primero.
- **Dibujo:** línea con puntos y valores (debajo si es un mínimo); desde el último punto, línea fina hasta el final de la región. Volumen amarillo, velocidad y Pitch Bend verdes, Sustain naranja. Detrás, muy tenues, las notas y los otros parámetros usados. En Track, relleno bajo la línea.
- **Puntero:** mover un punto (no pasa de sus vecinos); doble clic en vacío lo crea y en un punto lo borra; un tramo sube y baja entero; en vacío, recuadro de toda la altura; `Supr` borra. Con varios puntos, los valores cambian en proporción y la etiqueta dice `129.0%`.
- **Lápiz:** dibuja la línea y borra lo que pisa. En Note Velocity traza una recta y las notas toman su altura.
- El primer punto de Pitch Bend crea otro en 0 al empezar la región; en Track, otro al empezar el proyecto. MIDI Volume, no.
- **Collapse Mode** (botón naranja): solo las filas de las notas usadas, con su nombre en vez del teclado.

*OpenLogic:* igual, desde el 28-12-2026. Diferencias en `pendientes.md`.

### Bounce Regions in Place [10]
Hoja con el fondo oscurecido. Name `X_bip` · Destination ◉ New Track ○ Selected Track · One File · Source ○ Leave ◉ Mute ○ Delete · Include Instrument Multi-Outputs · Bypass Effect Plug-ins · Bounce Second Loop Pass · ✓ Include Audio Tail in File · Include Audio Tail in Region · ✓ Include Volume/Pan Automation · Normalize: Overload Protection Only · Restore Defaults, Cancel, OK.

*OpenLogic* tiene las mismas opciones; `Include Instrument Multi-Outputs` sale apagado. Qué se ha probado, en `pendientes.md`.

## 7. Animaciones

Grabado a 60 fotogramas por segundo desde la pantalla del PC. Es un emulador, así que solo cuenta **si algo se anima**, no cuánto dura.

| Qué | Resultado |
|---|---|
| Abrir el Mixer | Un solo fotograma. Sin deslizarse |
| Abrir y cerrar List Editors | Un solo fotograma |
| Abrir y cerrar el Inspector | Un solo cambio visible |
| Desplegar una pila, ver automatización | De golpe a la vista; sin medir |
| Cerrar un menú | Se ve a medio fundir en la grabación. Duración sin medir |

Confirma la regla de `animaciones.md`: *lo que cambia la distribución de la ventana lo hace en un fotograma; solo se funde lo que flota.* **No hay que cambiar nada ahí.**

## 8. No se vio
- Step Sequencer, Score y Session Player por dentro; las ventanas de Settings, Project Settings y Customize Control Bar.
- Editar automatización con el ratón.
- Submenús Time Stretching Algorithm, Convert Automation, Output ▸ con varias salidas.
- Los cursores: no salen en las capturas.
- El sonido: no se ha escuchado nada, todo lo de audio es lo que muestra la pantalla.

## Arrastres y cursores (30-12-2026)
Visto en Logic Pro 13, con los cursores leídos de la pantalla. Igualado en OpenLogic.

**Mover una pista por su cabecera**
- La cabecera flota pegada al ratón, opaca. Las demás se apartan y dejan un hueco oscuro.
- Las regiones y los números de pista no cambian hasta soltar.
- Una pista se aparta cuando el ratón pasa de su mitad. Al llegar al borde, la lista se desplaza.

**Mover una región**
- La original se queda al 50 % y sin contenido, también en MIDI. La etiqueta dice cuántas pistas se ha movido (`+2`).
- Con varias: *Mover varios pasajes* y un círculo rojo con cuántas son.

**Estirar (`⌥` + borde)**
- La región se estira en vivo, con su onda. Una sola línea en el borde y la etiqueta *Estirar*, con posición, duración y diferencia.

| Dónde | Cursor |
|---|---|
| Cabeceras, regiones y al moverlas; Cycle | Flecha |
| Arrastrar una cabecera | Mano abierta |
| Copiar una región, o llevar algo del Browser donde se puede soltar | Flecha con `+` verde |
| Borde de una región | Corchete entre dos triángulos |
| Parte alta del borde derecho | Corchete y flecha circular |
| `⌥` + borde | Corchete entre rayas de onda |
| Entre dos cabeceras | Raya entre dos triángulos, arriba y abajo |
| Regla y cabezal | Dos triángulos a los lados |

Los de OpenLogic son dibujos propios (`logic_cursors.cc`); la flecha es la de Windows. Los de fundido no se han visto en Logic.
