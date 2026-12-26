# Efectos de audio

Valores = los que muestra el plugin recién insertado en un canal estéreo de instrumento («Preajuste por omisión»).
Los límites entre corchetes son los impresos junto al control.

## Ventana común de plugin
- Barra: cerrar · nombre del canal · botón de enlace arriba a la derecha.
- Botón de encendido (bypass) · menú de preajustes · ‹ › · Comparar · Copiar · Pegar · Deshacer · Rehacer · Visualización (tamaño) · eslabón (enlace: reutiliza la misma ventana). Los de tipo dinámico añaden «Cadena lateral».
- En ventanas estrechas desaparecen Copiar/Pegar/Deshacer/Rehacer.
- Comparar se enciende en azul al modificar un preajuste.
- Menú de preajustes: Deshacer · Rehacer · Incluir pasos de Deshacer del módulo en el historial del proyecto · Siguiente ] · Anterior [ · Copiar · Pegar · Cargar… · Guardar · Guardar como… · Guardar una copia como… · Guardar como ajuste por omisión · Recuperar por omisión · Eliminar · carpetas de preajustes
- Visualización: Controles · Editor ✓ · 50 / 75 / 100 / 125 / 150 / 175 / 200 %
- Algunos plugins tienen una flecha › abajo a la izquierda con parámetros ampliados.

## Catálogo
| Categoría | Plugins |
|---|---|
| Amps and Pedals | Amp Designer, Bass Amp Designer, Pedalboard, Stompboxes ▸ (Delay, Distortion, Dynamics, Filter, Modulation, Pitch) |
| Delay | Delay Designer, Echo, Sample Delay, Stereo Delay, Tape Delay |
| Distortion | Bitcrusher, ChromaGlow, Clip Distortion, Distortion, Distortion II, Overdrive, Phase Distortion |
| Dynamics | Adaptive Limiter, Compressor, DeEsser 2, Enveloper, Expander, Limiter, Multipressor, Noise Gate |
| EQ | Channel EQ, Linear Phase EQ, Match EQ, Single Band EQ, Vintage EQ Collection ▸ (Console, Graphic, Tube) |
| Filter | AutoFilter, EVOC 20 Filterbank, EVOC 20 TrackOscillator, Fuzz-Wah, Spectral Gate |
| Imaging | Binaural Post-Processing, Direction Mixer, Stereo Spread |
| Metering | BPM Counter, Correlation Meter, Level Meter, Loudness Meter, MultiMeter, Tuner |
| Modulation | Chorus, Ensemble, Flanger, Microphaser, Modulation Delay, Phaser, Ringshifter, Rotor Cabinet, Scanner Vibrato, Spreader, Tremolo |
| Multi Effects | Beat Breaker, Phat FX, Remix FX, Step FX |
| Pitch | Pitch Correction, Pitch Shifter, Vocal Transformer |
| Reverb | ChromaVerb, EnVerb, SilverVerb, Space Designer |
| Specialized | Exciter, SubBass |
| Utility | Auto Sampler, Gain, I/O, Test Oscillator |

## Dynamics
### Compressor
- Modelos (7): Platinum Digital ✓ · Studio VCA · Studio FET · Classic VCA · Vintage VCA · Vintage FET · Vintage Opto
- Threshold [-50…0 dB] · Ratio [1…30:1] · Make Up [-20…50 dB] · Knee [0…1.0] · Attack [0…200 ms] · Release [5…5000 ms] · Auto (release) ✓
- Auto Gain: Off · 0 dB · -12 dB ✓
- Input Gain y Output Gain [-30…30 dB] · Mix [Input · 1:1 · Output]
- Limiter: On + Threshold [-10…0 dB] con LED · Distortion: Off ✓ · Soft · Hard · Clip
- Pantalla: Meter ✓ (aguja de reducción, -50…0) / Graph. Pestañas Side Chain / Output ✓
- Vúmetros de entrada y salida (+3…-60). Cadena lateral: Interna
### Adaptive Limiter
Gain 3.0 dB [0…12] · Out Ceiling 0.0 dB [-2…0] · Lookahead 50 ms [20…200] · Remove DC Offset On · True Peak Detection Off · Optimal Lookahead 20 ms (Apply). Medidores Input / Reduction / Output.
### DeEsser 2
Threshold -9.5 dB [-60…0] · Max Reduction 20.0 dB [25…0] · Frequency 7001 Hz [1200…12k] · Mode Relative · Range Split ✓ / Wide · Filter (dos formas: estante / campana ✓) · Filter Solo Off. Medidores Detection / Reduction.
### Enveloper
Threshold -100 dB · Attack: Gain 0 %, Time 20 ms · Release: Gain 0 %, Time 200 ms · Out Level 0 dB · Lookahead 1 ms. Dibuja la envolvente.
### Expander
Threshold -20 dB [-50…0] · Ratio 0.80:1 [0.5…1] · Gain 0.0 dB [-50…20] · Knee 1.0 · Attack 0 ms [0…200] · Release 98 ms [2…2000] · Auto Gain On · Output Clip Soft · Mode Peak ✓ / RMS. Cadena lateral.
### Limiter
Gain 0.0 dB [-20…20] · Release 250 ms [2…2000] · Output Level -0.0 dB [-10…0] · Lookahead 5 ms [0…10] · Mode Precision · True Peak Detection On.
### Multipressor (4 bandas)
Crossover 160 / 1100 / 7500 Hz. Por banda: Gain Make-up, Compr Thrsh, Ratio, Peak/RMS, Attack, Release, Expnd Thrsh, Ratio, Reduction, Byp, Solo.
| | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Compr Thrsh (dB) | -18 | -15 | -15 | -12 |
| Ratio | 2.511 | 2.022 | 2.022 | 2.022 |
| Peak/RMS (ms) | 200 | 100 | 100 | 50 |
| Attack (ms) | 2 | 2 | 2 | 2 |
| Release (ms) | 61 | 49 | 49 | 49 |

Expansor: -50 dB, 1.00, 0 dB en todas. Global: Autogain Off · Lookahead 2 ms · Out 0.0. Los separadores de banda se ven en la gráfica.
### Noise Gate
Modo Gate ✓ / Ducker · Threshold -50 dB [-100…0] · Reduction -100 dB · Attack 3 ms [0…100] · Hold 40 ms [0…1k] · Release 10 ms [0…10k] · Hysteresis -3.0 dB · Lookahead 0 ms · LED Open / Close · Filtro lateral: Characteristics Bandpass, High Cutoff 20000 Hz, Low Cutoff 20 Hz, Monitor Off. Cadena lateral.

## EQ
### Channel EQ (8 bandas)
| Banda | Freq | Ganancia / pendiente | Q | Al insertar |
|---|---|---|---|---|
| Corte de graves | 20 Hz | 12 dB/Oct | 0.71 | apagada |
| Estante de graves | 75 Hz | 0 dB | 1.00 | activa |
| Paramétrica 1 | 100 Hz | 0 dB | 0.60 | activa |
| Paramétrica 2 | 250 Hz | 0 dB | 0.30 | activa |
| Paramétrica 3 | 1040 Hz | 0 dB | 0.41 | activa |
| Paramétrica 4 | 2500 Hz | 0 dB | 0.20 | activa |
| Estante de agudos | 7500 Hz | 0 dB | 1.00 | activa |
| Corte de agudos | 20000 Hz | 24 dB/Oct | 0.71 | apagada |

Gain maestra 0 dB [±15] · Analyzer (Post) · Q-Couple · HQ · Processing Stereo. Eje de frecuencia 20 Hz–20 kHz logarítmico; escala del analizador 0…60 y de la EQ ±15. Los iconos superiores encienden cada banda.
### Linear Phase EQ
Igual que Channel EQ, sin HQ; fondo gris. Difieren: paramétricas 100 / 250 / 750 / 2500 Hz con Q 0.60; estante de agudos Q 0.71.
### Match EQ
Fases Current (Learn) → Reference (Learn) → EQ Curve (Match) · Analyzer Pre · Smoothing 4.0 · Channel L&R · Hide Others · Channel Link 100 % · Phase Linear ✓ / Minimal / Minimal Zero Latency · Apply +100 % · View Current Material · cadena lateral. Admite arrastrar archivos de audio.
- Fade Extremes (apagado): LF Bottom Min, LF Top 100 Hz, HF Bottom 10020 Hz, HF Top 20000 Hz · Analyzer Top 0 dB
### Single Band EQ
Modo Low Cut ✓ · Low Shelf · Parametric · High Shelf · High Cut. Frequency 1000 Hz [20…20k] · Slope 24 dB/Oct [6…48] · Q 0.71 [0.10…100].
### Vintage Console EQ
Low Cut 50 / 80 / 160 / 300 Hz · Low Gain ± con Low Freq 35 / 60 / 110 / 220 Hz · Mid Gain ± con Mid Freq 0.36 / 0.7 / 1.6 / 3.2 / 4.8 / 7.2 kHz · High Gain ±. Salida: Drive · Output Model Smooth · Phase Natural · Volume 0 dB. Interruptor In.
### Vintage Graphic EQ
10 bandas ±12 dB: 31, 63, 125, 250, 500, 1k, 2k, 4k, 8k, 16k · Tune 0. Salida: Drive [0…11] · Output Model Punchy · Phase Natural · Volume 0 dB.
### Vintage Tube EQ
Sección superior: Low Boost, Low Atten, Low Freq 20 / 30 / 60 / 100 Hz, High Boost, High Bandwidth, High Freq [1…16 kHz], High Atten, High Atten Sel 5 / 10 / 20 kHz.
Sección inferior: Low Freq 0.2 / 0.3 / 0.5 / 0.7 / 1.0 kHz, Low Peak, Dip Freq 0.2 a 7 kHz, Dip, High Freq 1.5 / 2 / 3 / 4 / 5 kHz, High Peak.
Mandos de 0 a 10 · un interruptor In por sección · Drive · Output Model Silky · Phase Natural · Volume 0 dB.

## Delay
### Delay Designer (multitap)
Pantalla de taps con vistas Cutoff · Reso · Transp · Pan · Level ✓, Autozoom y mute. Sync, Grid 1/16, Swing 50 % · Start / Last Tap (para marcar taps tocando) · Feedback: Tap A, -6 dB · Mix Dry / Wet.
Por tap: filtro HP 0 Hz – LP 22000 Hz, slope 6 / 12 dB, reso 5 %, pitch/transp, flip, pan center, spread +100 %, mute, level 0 dB. Tap inicial A a 1000 ms. Los taps se nombran con letras.
### Echo
Note 1/8 (mando con figuras, :2, x2) · Feedback 64 % · Color 37 · Dry 96 % · Wet 78 %.
### Sample Delay
Delay Left / Right 0 [0…10k] · Link L & R · Unit Samples ✓ / ms.
### Stereo Delay
Por lado: Input · Delay Time (500 / 250 ms) · Note (1/4 izq., 1/8 der.) · :2 / x2 · Deviation 0 % · Low Cut 20 Hz – High Cut 20 kHz · Feedback 35 % + Phase · Crossfeed 0 % + Phase.
Global: Routing Straight · Tempo Sync ✓ · Stereo Link. Output Mix 30 % / 30 %.
### Tape Delay
Tempo Sync ✓ · Delay Time 500 ms · Note 1/4 · Deviation 0 % · Smoothing 40 ms · Clip Threshold 0 dB [±20] · Spread 0 · Tape Head Mode Clean ✓ / Diffuse · Low Cut 20 – High Cut 20000 Hz · LFO Rate 0.20 Hz [0…10], Intensity 0 % · Flutter Rate 0 Hz [0…10], Intensity 0 % · Feedback 16 % · Freeze Off · Dry 70 % · Wet 30 %.

## Reverb
### ChromaVerb
Tipo de sala Room (menú) · páginas Main ✓ / Details · Damping EQ editable de 4 puntos (eje % y segundos) con visualización animada de partículas conmutable.
Attack 0 % · Size 60 % · Density 60 % · Predelay 8 ms (sync) · Decay 1.10 s [0.3…100] (sync) · Freeze · Distance 50 % · Dry 100 % · Wet 50 %.
### EnVerb
Envolvente gráfica: Dry Signal Delay 50 ms · Predelay 10 ms · Attack 50 ms · Decay 10 ms · Sustain 0 % · Hold 10 ms · Release 20 ms. Density 100 % · Spread 100 % [0…200] · High Cut 5000 Hz [1k…12k] · Crossover 500 Hz [100…1k] · Low Freq Level 0 dB [-100…12] · Dry 75 % · Wet 25 %.
### SilverVerb
Predelay 20 ms [0…200] · Reflectivity 20 % · Size 70 [10…200] · Density/Time 100 % · Low Cut 410 Hz · High Cut 6000 Hz · Modulation (con encendido): Rate 0.65 Hz [0.1…100], Phase 60°, Intensity 0.51 · Dry 70 % · Wet 30 %.
### Space Designer (convolución)
- **Sampled IR**: selector de respuesta (1.8s_Large & Brite, Stereo) con forma de onda. Volume Env: Init Level 100 %, Attack 76.6 ms, Decay 1.22 s, LIN / EXP, End Level 30 %. Filter Env y Output EQ conmutables. Quality High · IR Offset 0 s · Reverse. Predelay 8 ms (sync) · Length 1.30 s · Size 100 % [10…1000] · X-Over 230 Hz [200…16k] · Lo Spread 38 % · Hi Spread 100 % · Dry 0 dB · Wet -10 dB · Input (estéreo / mono / cruzado).
- **Synthesized IR**: añade Density Env y Definition 100 %. Init 10 % · Attack 0 s · Decay 3.00 s · End 0 % · EXP · Predelay 11 ms · Length 3.00 s · X-Over 710 Hz · Spreads 100 %.
- Preajustes: Large, Medium, Small Spaces · Warped Effects · Surround Spaces · HD Surround Spaces.

## Amps and Pedals
### Amp Designer
- Gain · EQ (Bass, Mids, Treble) · Reverb On/Off + Level · Effects On/Off, Depth, Speed, Sync/Free, Trem/Vib · Presence · Master · Output. Panel compacto con ▸. El micro se arrastra delante de la caja.
- Modelos (25 + Customized), con amplificador y caja asociados:
  Small / Large / Mini Tweed Combo · Large Black Panel / Silver Panel / Mini Black Panel / Small Brown Panel Combo · Blues Blaster Combo · Vintage British / Modern British / Brown Stack · British Blues Combo · Modern American Stack · Studio Combo · British Combo ✓ · Small British / Boutique British Combo · Sunshine Stack · Small Sunshine Combo · Stadium Stack / Combo · Boutique Retro Combo · High Octane / Turbo Stack · Pawnshop Combo · Clean Preamp
- Cajas: Tweed 1x12, 4x10, 1x10 · Black Panel 4x10 · Silver Panel 2x12 · Black Panel 1x10 · Brown Panel 1x12, 1x15 · Vintage British / Modern British / Brown 4x12 · British Blues 2x12 · Modern American 4x12 · Studio 1x12 · British 2x12 ✓, 1x12 · Boutique British 2x12 · Sunshine 4x12, 1x12 · Stadium 4x12, 2x12 · Boutique Retro 2x12 · High Octane / Turbo 4x12 · Pawnshop 1x8 · Direct
- Micros: Condenser 87, 414 · Dynamic 20, 57, 421, 609 · Ribbon 121 ✓
- Voces de EQ: British Bright ✓ · Vintage · US Classic · Modern · Boutique
- Reverbs (lista recortada por arriba): Vintage, Simple, Mellow, Bright, Dark, Resonant, Boutique Spring · Sweet, Rich ✓, Warm Reverb
### Bass Amp Designer
Bright · canal I/II · Gain · EQ On + Bass, Mid (1·2·3), Treble, selectores Low y High · EQ gráfico 40, 100, 250, 625, 1560, 3900, 6600 Hz con Type y Pre/Post · Compressor On, Soft/Hard, Comp, Gain · Master. Pie: Model Modern Amp · Amp Modern Amp · Cabinet Modern 15" · mezcla Amp ↔ Direct Box · Mic Dynamic 20 · Output.
### Pedalboard
Área de pedales vacía («arrastra pedales aquí»), zona de enrutamiento encima, navegador a la derecha con filtro Show All e Import Mode, panel de macros desplegable (›).
Filtro del navegador: Show All ✓ · Distortion · Pitch · Modulation · Delay · Filter · Dynamics · Utility.
### Stompboxes (pedales sueltos, insertables como plugin)
Valores al insertarlos. Los rangos entre corchetes son **estimados** por la posición del mando, no leídos. `d` = con puntillo, `t` = tresillo. Con Sync, el tiempo es un valor de nota; sin él, ms o Hz. Se anota el que se vio.
- **Delay**
  - Blue Echo: Sync On · Time 1/8 · Repeats 73 % [0…200] · Mix 20 % [0…100] · Tone Cut Off / Low ✓ / High · Mute Off
  - Spring Box: Time Short / Medium ✓ / Long · Tone 0 [-50…50] · Style Boutique ✓ / Simple / Vintage / Bright / Resonant · Mix 38 % [0…100]
  - Tie Dye Delay: Sync On · Time 1/8d · Feedback 81 % [0…200] · Mix 20 % [0…100] · Tone 65 % [0…100] · Type Dark / Bright ✓ · Input Listen Off
  - Tru-Tape Delay: Sync On · Time 1/4 · Feedback 68 % [0…200] · Mix 19.5 % [0…100] · Hi Cut 1600 Hz [200…20000] · Lo Cut 170 Hz [20…500] · Dirt 82 % [0…100] · Flutter 80 % [0…100] · Mode Normal ✓ / Reverse
- **Distortion**
  - Candy Fuzz: Drive 6 dB [0…24] · Level -8.1 dB [-20…4]
  - Double Dragon: Input 0 dB [-20…20] · Drive 19.2 dB [0…32] · Tone 74 % [0…100] · Squash 65 % [0…100] · Contour 41 % [0…100] · Mix 79 % [0…100] · Level 0 dB [-20…20] · Mode Fat ✓ / Bright
  - Fuzz Machine: Fuzz 45.6 dB [0…60] · Tone 0.69 [0…1] · Level 2 dB [-16…20]
  - Grinder: Grind 39.2 dB [0…60] · Filter 460 Hz [100…4000] · Level -5 dB [-20…16] · Mode Full / Scoop ✓
  - Grit: Distortion 15 dB [0…60] · Filter 5900 Hz [500…20000] · Volume -10.4 dB [-20…8]
  - Happy Face Fuzz: Fuzz 30 dB [0…30] · Volume -20 dB [-40…0]
  - Hi-Drive: Level 16.4 dB [0…20] · Boost Mode Treble ✓ / Full
  - Monster Fuzz: Roar 37 dB [0…40] · Growl 14.6 dB [0…20] · Tone 35 % [0…100] · Texture 23 % [0…100] · Grain 47 % [0…100] · Level -9 dB [-30…20]
  - OctaFuzz: Fuzz 28.6 dB [0…30] · Level -5.1 dB [-10…30] · Tone 46 % [0…100]
  - Rawk! Distortion: Crunch 32 dB [0…50] · Tone 38 % [0…100] · Level 2 dB [-5…30]
  - Tube Burner: Drive 22.7 dB [0…30] · Low -3.7 dB [-15…15] · Mid Freq 530 Hz [400…8000] · Mid Gain 3.2 dB [-15…15] · High -5.7 dB [-15…15] · Tone 4721.6 Hz [1000…18000] · Bias 0 % [0…100] · Squash 10 % [0…100] · Fat On · Output -6 dB [-30…15]
  - Vintage Drive: Drive 30 dB [0…60] · Tone 2000 Hz [300…5000] · Level -1 dB [-20…20] · Fat On
- **Dynamics**
  - Squash Compressor: Sustain -16.5 dB [-60…0] · Level 4 dB [-20…10] · Attack Fast / Slow ✓
- **Filter**
  - Auto-Funk: Cutoff 26 % [0…100] · Sensitivity -16 dB [-16…20] · BP/LP BP / LP ✓ · Up/Down Up ✓ / Down · Hi/Lo Hi / Lo ✓
  - Classic Wah: Pedal Position 0.517 [0…1]
  - Graphic EQ: 0.1 kHz -2.52 dB [-12…12] · 0.2 kHz -0.84 dB [-12…12] · 0.4 kHz 1.656 dB [-12…12] · 0.8 kHz -1.128 dB [-12…12] · 1.6 kHz 1.944 dB [-12…12] · 3.2 kHz 2.496 dB [-12…12] · 6.4 kHz 5.016 dB [-12…12] · Level 2.496 dB [-12…12]
  - Modern Wah: Pedal Position 0.172 [0…1] · Mode Retro Wah / Modern Wah ✓ / Opto Wah 1 / Opto Wah 2 / Volume · Q 0 [-50…50]
- **Modulation**
  - Flange Factory: Sync Off · Rate 0.69 Hz [0.01…5] · Depth 10 % [0…100] · Reso 0 % [0…100] · Mix 59.7 % [0…100] · Wave Sine ✓ / Tri / Up / Down · Shape 0 [-100…100] · Curve 0 % [-100…100] · Manual 2.8 ms [0.1…30] · Low 20 Hz [20…2000] · High 6000 Hz [200…20000]
  - Heavenly Chorus: Sync Off · Rate 0.17 Hz [0.05…5] · Depth 67 % [0…100] · Feedback 0 % [0…100] · Density 71 % [0…100] · Bright On
  - Phase Tripper: Sync Off · Rate 0.14 Hz [0.01…6] · Feedback 30 % [0…100] · Depth 67 % [0…100]
  - Phaze 2: Sync On · Phaser 1 Rate 1.5 Bars · Phaser 1 Order 9 [4…12] · Phaser 1 Feedback 29 % [0…100] · Phaser 1 Sweep Floor 66 Hz [20…20000] · Phaser 1 Sweep Ceiling 550 Hz [20…20000] · Phaser 1 Tone 1 [-100…100] · Phaser 2 Rate 1/2 · Phaser 2 Order 7 [4…12] · Phaser 2 Feedback 20 % [0…100] · Phaser 2 Sweep Floor 650 Hz [20…20000] · Phaser 2 Sweep Ceiling 20000 Hz [20…20000] · Phaser 2 Tone -1 [-100…100] · Output Mix 55 % [0…100]
  - Retro Chorus: Sync Off · Rate 5.4 Hz [0.1…15] · Depth 67 % [0…100]
  - Robo Flanger: Sync Off · Rate 0.37 Hz [0.01…3] · Depth 28.5 % [0…100] · Feedback 32 % [0…100] · Manual 7.4 ms [0.1…30]
  - Roswell Ringer: Type Linear / Exp ✓ · Freq Coarse -48 [-100…100] · Freq Fine -0.2 [-1…1] · Feedback 48 % [0…100] · Mix 100 % [0…100]
  - Roto Phase: Sync Off · Rate 2.1 Hz [0.05…8] · Intensity 49 % [0…100] · Type Vintage ✓ / Modern
  - Spin Box: Speed Slow / Brake / Fast ✓ · Response 1.35 [0.5…3] · Fast Rate 6 Hz [3…7] · Drive 7.1 dB [0…12] · Cabinet Wood / Proline ✓ / Single / Split · Bright Off
  - The Vibe: Sync Off · Rate 1.7 Hz [0.1…10] · Depth 100 % [0…100] · Type V1 / C1 / V2 ✓ / C2 / V3 / C3
  - Total Tremolo: Sync On · Rate 1/4t · Depth 80 % [0…100] · Wave 8 [0…100] · Smoothing 30 % [0…100] · Volume 3 dB [-12…12] · Speed Half / Normal / Double ✓ · Speed Up Off · Slow Down Off
  - Trem-O-Tone: Sync On · Rate 1/8 · Depth 100 % [0…100] · Level 2 dB [-12…12]
- **Pitch**
  - Dr. Octave: Direct 61.7 % [0…100] · Octave 1 76.9 % [0…100] · Octave 2 37.1 % [0…100] · Drive 68.6 % [0…100]
  - Wham: Pedal Position 1 [0…1] · Tune 24 [-24…24, 32 valores] · Mix 100 % [0…100]

Por verificar: nombres de los estilos de Spring Box (solo se vio Boutique).

## Distortion
### Bitcrusher
Mode Fold / Clip ✓ / Wrap · Drive 3.0 dB [0…50] · Resolution 8 bit [1…24] · Downsampling 1x [1…40] · Mix 100 % · Clip Level 0.0 dB (arrastrable en la gráfica de onda).
### ChromaGlow
Model: Retro Tube · Modern Tube ✓ · Magnetic · Squeeze · Analog Preamp. Style (con Modern Tube): Clean ✓ / Colorful. Drive 0 % · Bypass Below 120 Hz (conmutable, apagado) · Level In / Out 0.0 dB · Mix 100 %.
Low Cut: 24 dB/Oct, 500 Hz, Resonance 0.71, Pre ✓ / Post · High Cut: 24 dB/Oct, 4000 Hz, 0.71, Pre ✓ / Post.
### Clip Distortion
Input Gain 0 dB [±30] · Drive 6 dB [0…50] · Tone 730 Hz · Clip Filter 2000 Hz · Symmetry 0 % · Mix 50 % · LP Filter 730 Hz [20…20k] · High Shelving 3100 Hz [20…20k] · Gain 0 dB [±30] · Output Gain 0 dB [±30]. Puntos arrastrables en la gráfica.
### Distortion
Drive 6.0 dB [0…50] · Output -0.0 dB [-40…20] · Tone 980 Hz [20…20k] · Level Compensation On.
### Distortion II
Pre Gain · Drive · Tone · tipo Nasty (menú) · panel ampliado ›.
### Overdrive
Como Distortion, con Drive 6.00 dB [0…24] y curva de recorte más suave.
### Phase Distortion
Monitor Off · Cutoff 4200 Hz [20…20k] · Resonance 50 % · Intensity 60 % · Phase Reverse Off · Delay 30.3 % · Mix 40 %.

## Filter
### AutoFilter (cadena lateral)
- Filter: Cutoff 50 % · Resonance 0 % · Fatness 0 % · Spread 0.00 · Envelope 50 % · LFO 0 % · State Variable (HP, BP, LP, Peak) o 4-Pole Lowpass 6 / 12 / 18 / 24 ✓
- Distortion: Pre Filter 0 % y Post Filter 0 % [0…400], Mode Classic
- Envelope: Threshold -20 dB · Dynamic 50 % · Attack 0 ms · Decay 52 ms · Sustain 50 % · Release 52 ms
- LFO: sync ✓ · Rate 1/1 [32 bars…DC] · Sync Phase 180° · Stereo Phase 0° · Retrigger Off · Waveform (5 formas, triángulo ✓) · Pulse Width 50 %
- Out: Dry Signal 0 % · Main Out 0.0 dB. Cada sección tiene encendido propio.
### EVOC 20 Filterbank
Dos bancos de filtros A (azul) y B (verde) dibujables, 80–8000 Hz · Bands 20 · Formant Shift · Resonance · lowest / highest · Slope 1 · Boost A / B · Fade AB · LFO Shift (4 Bars) y LFO Fade (1/1) con Rate, Intensity y onda · Overdrive · Level · Stereo Mode s/s · Stereo Width.
### EVOC 20 TrackOscillator (vocoder, cadena lateral)
Analysis In Track, Synthesis In Track · Attack · Release · Freeze · Bands 10 · FM Ratio 1.000 · FM Int · Tune Coarse 0, Fine 440.00 · Pitch Quantize (Strength, Glide, Root/Scale Chromatic, Max Track 200 Hz) · 80–8000 Hz · Formant Stretch, Formant Shift, Resonance · LFO (7 ondas, Shift/Pitch Intensity, Rate 0.99 Hz) · U/V Detection: Sensitivity, Mode Blend, Level · Signal Voc · Level · Stereo Mode m/s · Stereo Width.
### Fuzz-Wah (cadena lateral)
Auto Wah (tipo Modern Wah; Auto Gain, Relative Q, Wah Level, Depth, Attack, Release, Range) · Comp (Ratio) · Fuzz (Gain, Tone). Cada bloque se enciende por separado.
### Spectral Gate
Threshold -30 dB · Speed 0.499 Hz · CF Modulation 0 % · BW Modulation 0 % · Center Freq 20 Hz · Bandwidth 20000 Hz · Low Level -100 dB · Super Energy 0.0 dB · Sub Energy -20.0 dB · High Level -100 dB · Gain 0 dB.

## Imaging
### Binaural Post-Processing
Compensation Mode: Headphone DF – averaged over all directions (menú) · CTC-Speaker Angle 60° (atenuado).
El menú de Compensation Mode no llegó a abrirse: opciones **no verificadas**.
### Direction Mixer
Input LR ✓ / MS · Split Off (Crossover 200 Hz) · Direction 0.0° · Spread 1.00.
### Stereo Spread
Lower Int. 100 % · Upper Int. 100 % · Lower Freq. 20 Hz · Upper Freq. 20000 Hz · Order 12. Gráfica con el reparto L/R por frecuencia.

## Metering
### BPM Counter
Lectura grande 000,0 · botones :2 y x2. Sin preajustes.
### Correlation Meter
Barra -1…0…+1 (rojo → verde) · orientación Horizontal 100 % (menú) · panel ampliado ›.
### Level Meter
Level Peak (menú) · L / R · escala -60…+6 dB · marca de referencia en -12 · orientación Horizontal 100 %.
### Loudness Meter
LUFS M / S / I · escala -60…+6 · marca ajustable cerca de -14 · LU Range · Integrated · Start · Reset.
### MultiMeter
- **Analyzer**: Top +5 dB · Range 60 dB · Detection Left / Right / LRmax / Mono ✓ · Mode RMS Slow / RMS Fast / Peak ✓ · Analyzer Bands 63 · Peak 2 s, Hold, Reset · Return Rate 11.8 dB/s. Eje 16 Hz–16 kHz.
- **Goniometer**: Auto Gain 50 % · Decay 500 ms [10…1000] · Peak 2 s, Hold, Reset.
- Lateral común: LUFS (LU-I, LU-S), nivel L/R Peak & RMS, Return Rate 11.8 dB/s, correlación.
- Visualización «Full: 75 %» (hay otros tamaños/secciones en el menú, no verificados).
### Tuner
Aguja -50…+50 cents · afinación 440.0 Hz · 0 cents · M (silenciar).

## Modulation
### Chorus
Rate 0.500 Hz [0…20] · Intensity 10 % · D-Mode Off · Mix 30 %.
### Ensemble
LFO1 0.900 Hz / 16 % · LFO2 3.800 Hz / 8 % · Random 2.0 Hz / 0 % (cada uno con encendido, dibujados en la gráfica) · Voices 3 [1…8] · Stereo Spread 100 % · Phase 0 % · Volume Compensation 0.2 dB [±10] · Output Mix 30 %.
### Flanger
Sync · Rate 0.133 Hz [0…20] · Intensity 50 % · Feedback 67 % · Mix 50 %.
### Microphaser
Sync · Rate 0.22 Hz [0…10] · Intensity 41 % · Feedback 37 %.
### Modulation Delay
Mod Intensity 25 % · Time 50 % (Flanger…Chorus) · Feedback +15 % · De-Warble Off · Constant Mod Off · D-Mode Off · Filter: Low Cut 20 Hz, High Cut 20 kHz · LFO: Rate 1 L/R 0.500 Hz, Rate 2 L/R 1.000 Hz [0…20], Mix 52/48 %, Link L & R ✓, Phase +180° · Volume Mod 50 % · Output Mix 50 %.
### Phaser
Sweep: Stages 12 [4…12], Ceiling 13200 Hz, Floor 550 Hz, Sweep Mode Squared · LFO: Rate 1 0.24 Hz, Rate 2 0.48 Hz [0…10, sync], Mix 90/10 %, Phase +180° · Feedback: Level 50 %, Warmth Off, Low Cut 20 – High Cut 20000 Hz (apagado) · Mix +50 %.
### Ringshifter (cadena lateral)
Modo Freq Shift Single / Dual ✓ · Ring Mod OSC / Side Chain · Oscillator: Frequency -0.096 Hz (lin / exp), Env Follow 0.000, LFO 0.244 · Delay Time 0 ms (sync), Level 0 · Feedback 0.63 · Stereo Width 0.80 · Dry/Wet 0.62 (Env Follow, LFO) · Env Follower (Sens, Attack 0.10 ms, Decay 0.10 ms) · LFO encendido: Symmetry 0, Smooth 1.00, Rate 2 Bars sync ✓.
### Rotor Cabinet
Mic Processing: Horn, Drum (Stereo Width), Balance · Motor: Acceleration, Max Rate, Motor Control Normal · Rotation Slow / Brake / Fast · Type Real Cabinet · Deflector On ✓ · Mic Position Front ✓ / Rear. Imagen del altavoz con los micros.
### Scanner Vibrato
Type C0, V1, C1, V2, C2, V3, C3 ✓ · Depth · Stereo Phase [Free, 0…360] · Rate Left / Right.
### Spreader
Rate 1.000 Hz [0.25…25] · Intensity 20 % · Channel Delay 0 samples [0…250] · Mix 100 %.
### Tremolo
Sync ✓ · Rate 1/4 · Depth 100 % · Smoothing 100 % · Offset 0° · Symmetry 50 % · Phase 180°. Gráfica de los dos canales con puntos arrastrables.

## Multi Effects
### Beat Breaker
Editores Time ✓ / Repeat / Volume · Length 4 Beats · De-click 50 % · Mix 100 % · menú ⋯ · Number of Slices 8. Gráfica entrada→salida en tiempos con marcadores de corte arrastrables y cursor de reproducción animado.
Patrones: Pattern Off · Custom ✓ · Half Time · Instant Triplet · Reverse End · Skip Around · Sleight of Hand · Hold Back · Scratch Back · Gate & Repeat · Instant Fill · lápiz para editar la lista.
Por corte: Input Beat y Output Beat (de medio en medio tiempo) · Speed 100 % · Input Time Curve 0 · Repeats 1 · Volume 0 dB · Volume Slope 0 % · Volume Curve 0 %.
### Phat FX (cadena lateral)
- Bandpass Classic: Low 20 Hz, High 20000 Hz, Low Res, Reject Mix, High Res · Filter LP 12dB Edgy (apagado): Cutoff, Res, Drive, Mix · Distortion en tres etapas: Bit Crush 0 %, Sat 15 %, Vari Drive 5 % · Mod FX Soft (apagado): Mix, Rate · Bass Enhancer Warm: Amount, Tune · Compressor Vintage VCA: Amount, Release
- Tipos — Bandpass: Classic ✓, Smooth, Edgy, Rich, Sharp, Gritty · Distortion: Soft Saturation, Diode, Tube, Scream, Vari Drive, Squared, Dirt, Grit, Bit Crusher, Downsampler, Exciter · Mod FX: Classic, Soft ✓, Doubler, Heavy · Bass Enhancer: Warm ✓, Classic, Clip · Compressor: Classic, Clip, Platinum, Studio VCA, Studio FET, Classic VCA, Vintage VCA ✓, Vintage FET, Vintage Opto · Limiter: Off, Hard Clipping, Soft Limiting ✓
- Filter: LP 12dB, BP 6dB y HP 12dB en Sharp, Smooth, Edgy, Rich, Clean, Gritty; LP 24dB, BP 12dB y HP 24dB en Edgy, Rich; Comb Neg, Comb PM, Comb Pos, Notch, Peaking; sigue con Bit Crusher, Dirt… (lista sin ver hasta el final)
- Valores: Low Res y High Res 35 % · Cutoff 632.5 Hz · Mod FX 50 %, 0.40 Hz · Bass 50 %, 90 Hz · Compressor -6 dB, 150 ms · Output -7.4 dB · Env Attack 0.25 s, Release 0.50 s, Depth 200 % · LFO 1/4, Depth 100 %
- Pad XY: X → BP Low Cut 75 % · Y → BP High Cut -75 % (dos destinos por eje)
- Env Follower, LFO 1, LFO 2 (Sine) con Target y Depth, apagados
- Master: Limiter Soft Limiting, Input, Mix, Output
- Orden de la cadena reordenable abajo: Bandpass → Bit Crush → Sat → Filter → Mod FX → Drive → Bass Enhancer → Compressor → Band Reject
### Remix FX
Pads XY Filter (Cutoff / Resonance) y Repeater (Rate / Mix), ambos con candado · tiras Gater y Bitcrusher/Downsampler · botones Reverse, Scratch, Tape Stop · ajustes · Reset.
- Todo apagado al insertarlo. Filter Cutoff -1.00 (dos sentidos), Resonance 0.05, Drive 0, Mode SVF ✓ / Phat · Wobble 4 Bars, Depth 0.91 · Orbit 2 Bars, Depth 0, Mode Phaser & Flanger · Repeater 1/1, Mix 0 · Reverb Time 1.0, Mix 0, Tone Medium · Delay 1/4d, Feedback 0 · Gater 1/8, Noise ✓ · Downsampler 81, Mode Classic ✓ / Extreme · Reverse 1/8 · Scratch 0.85 · Tape Stop 1/4
### Step FX
- Mod FX (apagado): Delay, Rate, Depth, Feedback, Mix · Filter LP 24dB Edgy ✓: Cutoff, Res, Mix · Distortion (apagado): Exciter, Dirt · Reverb Hall ✓: Time, Mix · Delay LP+LoCut (apagado): Feedback, Cutoff, Mix, Time L/R sync
- Pad XY: X → Step Mod 1 Depth -40 % · Y → Filter Resonance 25 %
- 3 Step Modulators (Filt Cut ✓, Gate Mix, Pan) de 16 pasos con altura por paso, ligaduras entre pasos, longitud ajustable · Depth, Rate, Swing · envolvente A 2 %, H 20 %, R 75 % · patrón Custom ‹ ›
- Valores: Cutoff 20 Hz, Res 30 % · Mod FX 15.1 ms, 0.40 Hz, Depth 50 %, Mix 50 % · Delay L 1/4, R 1/8d, Cutoff 6223 Hz, Mix 50 % · Reverb 1250 ms, Mix 25 % · Output +5 dB
- Step Mod 1: 1/16, 100 · 67.7 · 44.9 · 100 · 65.3 · 44.2 · 100 · 47.1 · 100 · 62.4 · 46.2 · 100 · 62.7 · 41 · 100 · 45.7, ligados 4-5 y 9-10. Step Mod 2 (Gate Mix): todos a 100. Step Mod 3 (Pan): un seno, 50 es el centro. Estos dos, A 50 %, H 0 %, R 50 %
- Cadena: Gate → Pan → Filter → Exciter → Dirt → Mod FX → Delay → Reverb. Master: Input, Mix, Output

## Pitch
### Pitch Correction
Root Note None · Scale/Chord Chromatic · teclado de una octava con Edit Scale ✓ / Bypass Notes / Bypass All · Show Pitch Input ✓ / Output · Correction ±100 cent · Neural Pitch Detection ✓ (Pitch Range Normal atenuado) · Response 122 ms · Tolerance 10 cent · Global Tuning ✓ (Reference 0 ct) · Detune 0 ct.
### Pitch Shifter
Semi Tones 7 [±12] · Cents 0 [±50] · Mix 25 % · Latency Comp Off · Stereo Link Normal ✓ / Invert · Timing Vocals (menú; Delay 10 ms y Crossfade 1 % atenuados).
### Vocal Transformer
Pitch 0 [±24] · Formant 0 [±24] · Robotize (Pitch Base A2, Tracking 0 %) · Mix 100 % · panel ampliado ›.

## Specialized
### Exciter
Frequency 2000 Hz (arrastrable) · Dry Signal On · Harmonics +10.6 % [0…200] · Color 1 ✓ / Color 2.
### SubBass
High: Ratio 2, Center 130 Hz, Bandwidth 0.26 Oct · Low: Ratio 2, Center 100 Hz, Bandwidth 0.33 Oct · Freq. Mix 57 · Dry 100 % · Wet 110 %.

## Utility
### Auto Sampler
Range Start C1 · Range End B5 · Sample Every 6 semi · Round Robin No · Sustain 10 s · Velocity Layers 1 · Velocity Response Linear · Auto Loop None (Start 40 %, End 90 %) · One Shot · Input Gain 0 dB · teclado con el rango y las notas que se muestrearán · Sample.
### Gain
Gain 0 dB [-96…24] · Phase Invert L / R · Balance 0 % · Swap L/R Off · Mono Off.
### I/O
Output Volume 0 dB · Output None · Input None · Input Volume 0 dB · Latency Detection Ping · Latency Offset 0 sam · Dry/Wet 100 % · Format Stereo ✓ / Mid/Side.
### Test Oscillator
- Test Tone ✓: Sine ✓ · White Noise · Pink Noise · Square · Needle Pulse · Frequency 1000 Hz [20…20k] · Decorrelated Off · Anti Aliased On
- Sine Sweep (contenido no abierto) · Level -12 dB [-96…6] · Dim. **Suena nada más insertarlo.**
