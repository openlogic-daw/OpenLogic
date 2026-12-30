# Efectos y sintetizadores de Logic Pro 13

Vistos uno a uno el 26-12-2026. Capturas en `referencias/logic13-mac/plugins/`, con el nombre del plug-in. Los números son **los del preset de fábrica**; entre paréntesis, el recorrido escrito en la escala. No se ha escuchado ninguno: esto dice qué controles tienen y cómo se ven, no cómo suenan.

Sirve para dos cosas: hacer versiones propias con la misma cara y los mismos parámetros, y saber qué preset de VST o LV2 puede cubrir cada hueco.

## 1. Qué tiene OpenLogic

- **Channel EQ**, con 8 bandas y espectro (a-EQ de Ardour, ampliado).
- De Ardour: a-Compressor, a-Delay, a-Expander, a-Reverb, a-EQ, a-FluidSynth y Reasonable Synth. Se abren con los controles genéricos de `logic_plugins`.
- **VST** del usuario. Es su prioridad y es lo que hoy cubre todo lo demás.

Ningún otro plug-in de esta lista existe. Marco de la ventana comparado en el apartado 2.

### Orden propuesto
| Orden | Plug-in | Por qué |
|---|---|---|
| – | Channel EQ con 8 bandas y espectro | **Hecho** |
| 2 | Compressor, con el modelo Platinum | El más usado; a-Compressor ya hace el trabajo de base |
| 3 | Gain, Limiter, Noise Gate, Tremolo | Pequeños y muy usados |
| 4 | Stereo Delay, Tape Delay, ChromaVerb | Los envíos a Aux casi siempre llevan uno de estos |
| 5 | DeEsser 2, Pitch Correction | Voz. La afinación puede usar el detector de `flex_dsp.cc` |
| 6 | Retro Synth y ES2 | Los sintetizadores con más uso y parámetros a la vista |
| – | Alchemy, Sculpture, Space Designer, Amp Designer | Enormes; mejor un VST |

## 2. La ventana común

- Esquinas redondeadas y **borde blanco cuando tiene el foco**; sin foco, atenuada.
- Arriba: cerrar en rojo, título con el **nombre de la pista**, botón de enlace a la derecha.
- Cabecera: encendido azul, menú de preset, `‹ ›`, **Compare** (azul si algo cambió), Copy, Paste, deshacer, rehacer, `Side Chain: None ⇅` si le toca, `View: 100 %`, cadena.
- El nombre del plug-in va **abajo, grande y centrado**. Un `>` abajo a la izquierda abre los parámetros extendidos.
- Si es estrecha desaparecen el texto `View:`, Copy/Paste y a veces deshacer/rehacer.
- Cambiar de plug-in en la ranura **cambia la ventana sin moverla**.

**Menú de preset** (`ventana-menu-presets`): Undo, Redo, Include Plug-in Undo Steps in Project Undo History | Next `]`, Previous `[` | Copy, Paste | Load…, Save, Save As…, Save A Copy As…, Save As Default, Recall Default, Delete | carpetas del plug-in.

**Menú View** (`ventana-menu-view`): Controls, ✓ Editor | 50, 75, 100, 125, 150, 175, 200 %.

*OpenLogic* (`logic_plugins.cc`), rehecha el 29-12-2026: las dos filas de Logic, con Compare, Copy, Paste, Undo y Redo propios, Side Chain, View (Controls y Editor), eslabón, Next y Previous (`]` y `[`), nombre grande en el pie y borde blanco. En el menú, Save Setting, Save Setting As…, Save As Default, Recall Default, Delete Setting y Reset Setting. **Faltan** Load… y el tamaño en porcentaje. `Send Keyboard to Plug-in`, `Inputs and Outputs…` y `Latency…` no están en Logic.

### Los estilos
| Estilo | Aspecto | Quién |
|---|---|---|
| **Azul** | Fondo azul noche, arcos y valores verde claro. Abre al 75 % | La mayoría de los efectos |
| **Azul turquesa** | Casi negro, valores turquesa | Pitch Correction, Beat Breaker |
| **Madera** | Marco de caoba, panel de cuero negro, letras doradas | Rotor Cabinet, Scanner Vibrato, Distortion II |
| **Granate** | Módulos rojizos, valores naranjas | Phat FX, Step FX |
| **Clásico** | Gris azulado con sliders celestes, sin rehacer | Enveloper, SubBass, Stereo Spread, Vocal Transformer |
| **Aparato** | Imita un equipo real | Compressor, Amp Designer, Vintage EQ, Retro Synth |

## 3. Amps and Pedals
| Plug-in | Parámetros |
|---|---|
| **Amp Designer** | Gain, Bass, Mids, Treble · Reverb on/off, Level · Effects on/off, Trem/Vib, Sync/Free, Depth, Speed · Presence, Master · Model British Combo, Amp British Amp, Cabinet British 2x12, Mic Ribbon 121 · Output |
| **Bass Amp Designer** | Modern Amp, Modern 15", Dynamic 20 · EQ gráfico 40, 100, 250, 625, 1560, 3900, 6600 Hz, Pre/Post · Bright, canal I/II, Gain, Bass, Mid (1·2·3), Treble · Compressor: Comp, Gain, Soft/Hard · Master · mezcla Amp y Direct Box |
| **Pedalboard** | Zona vacía: *Add stompboxes by dragging effects from the Pedal Browser here.* · Show All `⇅` · Import Mode |
| **Stompboxes ▸** | Los pedales sueltos: Delay, Distortion, Dynamics, Filter, Modulation, Pitch |

## 4. Delay
| Plug-in | Parámetros |
|---|---|
| **Delay Designer** | Sync, Grid 1/16, Swing 50 % · Start, Last Tap · Cutoff, Reso, Transp, Pan, Level · Autozoom · Feedback Tap A −6 dB, Mix Dry y Wet · por tap: filtro HP–LP 0–22000 Hz, pendiente 6/12, Reso 5 %, Pitch, Transp, Flip, Pan, Spread +100 %, Mute, Level 0,0 dB, Delay 1000 ms |
| **Echo** | Note 1/8, `:2` `x2` · Feedback 64 % · Color 37 · Dry 96 %, Wet 20 % |
| **Sample Delay** | Left 0, Right 0 (0–10k) · Link · Unit Samples o ms |
| **Stereo Delay** | Por lado: Input, Delay Time 500 y 250 ms, Note 1/4 y 1/8, Deviation, `:2` `x2`, Low Cut 20, High Cut 20000, Feedback 35 %, Crossfeed 0 %, dos Phase · Routing Straight, Tempo Sync, Stereo Link, Output Mix 30 y 30 % |
| **Tape Delay** | Tempo Sync, 666,6 ms, Note 1/4, Deviation, Smoothing 40 ms · Clip Threshold −5,4 (±20), Spread 0, Tape Head Mode Clean/Diffuse · Low Cut 520, High Cut 1500 · LFO Rate 0,38 Hz (0–10), Intensity 50 %, Flutter 1,6 Hz y 13 % · Feedback 61 %, Freeze Off · Dry 90, Wet 30 |

## 5. Distortion
| Plug-in | Parámetros |
|---|---|
| **Bitcrusher** | Mode Fold/Clip/Wrap · Drive 3 dB (0–50) · Resolution 8 bit (1–24) · Downsampling 1x (1–40) · Mix 100 % · Clip Level 0 dB · gráfica de la onda |
| **Clip Distortion** | Input Gain 0 (±30), Drive 15 (0–50), Tone 170 Hz, Clip Filter 4400 Hz, Symmetry −16 %, Mix 45 % · High Shelving 980 Hz, LP Filter 5300 Hz, Gain 0 · Output Gain +5 |
| **Distortion** | Drive 10 (0–50), Tone 1100 Hz, Output −0,5 (−40…20), Level Compensation On |
| **Distortion II** | Pre Gain, Drive, Tone, tipo Nasty. Madera |
| **Overdrive** | Drive 6 (0–24), Tone 980 Hz, Output 0, Level Compensation On |
| **Phase Distortion** | Monitor Off, Cutoff 4200 Hz, Resonance 50 %, Intensity 60 %, Delay 30,3 %, Mix 40 %, Phase Reverse Off |

## 6. Dynamics

### Compressor
Siete modelos. Comparten los controles; cambian la cara y lo que se muestra.

| Parámetro | De fábrica | Recorrido |
|---|---|---|
| Threshold | −20 dB | −50…0 |
| Ratio | 2:1 | 1–30, con marcas 1, 1.4, 2, 3, 5, 8, 12, 20, 30 |
| Make Up | 0 dB | −20…50 |
| Auto Gain | −12 dB | Off, 0 dB, −12 dB |
| Knee | ~0,7 | 0–1,0 |
| Attack | ~15 ms | 0–200 |
| Release | ~50 ms, Auto On | 5 ms–5 s |
| Input Gain, Output Gain | 0 dB | ±30 |
| Limiter | On, Threshold −10…0 | |
| Distortion | Off | Off, Soft, Hard, Clip |
| Mix | Output | Input, 1:1, Output |

Pantalla: **Meter** (aguja de reducción, −50…0) o **Graph** (curva y recorrido). Medidores de entrada y salida, +3…−60.

**Side Chain:** Detection Max o Sum, Peak o RMS (de fábrica Max y RMS) · Filter Off, Listen, On · Mode LP, BP, HP, ParEQ, HS · Frequency 32 Hz–8 kHz o más · Q 0,5–5 · Gain ±24, solo con ParEQ y HS.

| Modelo | Aspecto | No muestra |
|---|---|---|
| Platinum Digital | Azul metálico, perillas plateadas | – |
| Studio VCA | Rojo cepillado, medidor amarillo, luces rojas | Knee |
| Studio FET | Negro, medidor y textos ámbar | Knee |
| Classic VCA | Negro, medidor blanco y azul, luces ámbar | Knee, Attack, Release, Auto |
| Vintage VCA | Gris claro, perillas azules, medidor negro | – |
| Vintage FET | Plata cepillada, medidor naranja | – |
| Vintage Opto | Gris claro, perillas negras de pico, medidor crema | – |

Presets: 01 Drums, 02 Keyboards, 03 Guitars, 04 Voice, 05 Compressor Tools, 06 Compressor By Type.

### Los demás
| Plug-in | Parámetros |
|---|---|
| **Adaptive Limiter** | Medidores Input, Reduction, Output · Gain 3,0 dB (0–12) · Out Ceiling 0,0 (−2…0) · Lookahead 50 ms (20–200) · Remove DC Offset On · True Peak Detection Off · Optimal Lookahead 20 ms y Apply |
| **DeEsser 2** | Medidores Detection y Reduction · Threshold −9,5 (−60…0) · Max Reduction 20 (0–20) · Frequency 7001 Hz (1200–12k) · Mode Relative · Range Split/Wide · Filter, dos formas · Filter Solo Off |
| **Enveloper** | Threshold −100 dB · Attack: Gain 0 %, Time 20 ms · Release: Gain 0 %, Time 200 ms · Lookahead 1 ms · Out Level 0 dB |
| **Expander** | Threshold −20 (−50…0) · Ratio 0,80:1 (0,5–1) · Gain 0 (−50…20), Auto Gain On · Knee 1,0 · Attack 0 (0–200) · Release 98 ms (2–2000) · Output Clip Soft · Mode Peak/RMS |
| **Limiter** | Gain 0 (±20) · Release 250 ms (2–2000) · Output Level 0 (−10…1) · Lookahead 5 ms (0–10) · Mode Precision · True Peak On |
| **Multipressor** | 4 bandas, cruces 160, 1100, 7500 Hz · por banda: Gain Make-up 0; Compr Thrsh −18, −15, −15, −12; Ratio 2,511 y 2,022 ×3; Peak/RMS 200, 100, 100, 50 ms; Attack 2 ms; Release 61 y 49 ×3 ms; Expnd Thrsh −50, Ratio 1,00, Reduction 0; Byp, Solo · Autogain Off, Lookahead 2 ms, Out 0,0 |
| **Noise Gate** | Mode Gate/Ducker · Threshold −50 (−100…0) · Reduction −100 · Attack 3 ms (0–100) · Hold 40 (0–1k) · Release 10 (0–10k) · Hysteresis −3 dB · Lookahead 0 · luces Open y Close · Characteristics Bandpass, Monitor Off, High Cutoff 20000, Low Cutoff 20 |

## 7. EQ
| Plug-in | Parámetros |
|---|---|
| **Channel EQ** [09 de `logic13-mac`] | 8 bandas con icono de color: High Pass gris, Low Shelf naranja, cuatro paramétricas (verdes y azul), High Shelf morado, Low Pass · Hz, dB (o pendiente) y Q bajo cada una · Gain a la derecha · Analyzer Post/Pre, Q-Couple, HQ, Processing: Stereo |
| **Linear Phase EQ** | Igual que Channel EQ, sin HQ. Bandas 20, 75, 100, 250, 750, 2500, 7500, 20000 Hz · Q 0,71, 1,00, 0,60 ×4, 0,71, 0,71 · pendiente 12 y 24 dB/Oct |
| **Match EQ** | Current, Reference, EQ Curve con Learn, Learn, Match · Ease-In, Ease-Out, Limit Boost, Limit Cut · Analyzer Pre · Smoothing 4,0 · Channel L&R, Hide Others, Channel Link 100 % · Phase Linear · Apply +100 % |
| **Single Band EQ** | Low Cut, Low Shelf, Parametric, High Shelf, High Cut · 1000 Hz · Slope 24 (6–48) · Q 0,71 (0,10–100) |
| **Vintage Console EQ** | Low Cut 50, 80, 160, 300 Hz · Low Gain, Freq 35, 60, 110, 220 · Mid Gain, Freq 0,36, 0,7, 1,6, 3,2, 4,8, 7,2 kHz · High Gain · Drive · Output Model Smooth, Phase Natural, Volume |
| **Vintage Graphic EQ** | Tune 0 · 31 Hz–16 kHz, ±12 dB · Drive 0–11 · modelo Punchy |
| **Vintage Tube EQ** | Low Boost y Atten, High Boost y Atten 0–10 · Low Freq 20, 30, 60, 100 · High Bandwidth · High Freq 1–16 kHz · Atten Sel 5, 10, 20 · segunda unidad: Low Freq 0,2–1,0, Low Peak, Dip Freq 0,2–7, Dip, High Freq 1,5–5, High Peak · Drive, modelo Silky |

**Channel EQ frente a OpenLogic:** tiene las ocho bandas y el espectro. Faltan Q-Couple, Processing y HQ. El texto de ayuda *Frequency, Gain / Slope and Q: drag up or down* no sale en Logic.

## 8. Filter
| Plug-in | Parámetros |
|---|---|
| **AutoFilter** | Cutoff 70 %, Resonance 10 %, Fatness 0, Spread 0,01, Envelope 0, LFO 14 % · tipos SV y LP de 4 polos, 6, 12, 18, 24 · Distortion Pre y Post Classic · Envelope: Threshold −20, Dynamic 50 %, A 0, D 52, S 50, R 52 · LFO 1/8, Sync Phase 180°, Stereo Phase 0°, Pulse Width 50 %, Retrigger On, Waveform · Dry 0 %, Main Out 0 |
| **EVOC 20 Filterbank** | 80–8000 Hz, 20 bandas · Formant Shift, Resonance, Boost A y B, Fade AB, Slope · LFO de Shift y de Fade · Overdrive, Level, Stereo Mode, Width |
| **EVOC 20 TrackOscillator** | Analysis In y Synthesis In: Track · Attack, Release, Freeze, 10 bandas · FM Ratio e Int, Tune 440, Pitch Quantize, Root/Scale Chrom, Max Track 200 Hz · Formant Stretch y Shift, Resonance, LFO 0,99 Hz · Sensitivity, Mode Blend, Level |
| **Fuzz-Wah** | Auto Wah Modern Wah: Auto Gain, Relative Q, Wah Level, Range, Depth, Attack, Release · Comp Ratio · Fuzz Gain, Tone |
| **Spectral Gate** | Threshold −30 · Speed 0,499 Hz, CF y BW Modulation 0 % · Center Freq 20 Hz, Bandwidth 20000 Hz · Super Energy 0, Sub Energy −20 · Low y High Level −100 · Gain 0 |

## 9. Imaging
| Plug-in | Parámetros |
|---|---|
| **Binaural Post-Processing** | Compensation Mode: Headphone DF – averaged over all directions · CTC-Speaker Angle 60° (apagado en ese modo) |
| **Direction Mixer** | Input LR/MS · Direction 0,0° · Spread 1,00 · Split Off, Crossover 200 Hz |
| **Stereo Spread** | Lower Int. 100 %, Upper Int. 100 % · Lower Freq. 20 Hz, Upper Freq. 20000 Hz · Order 12 · gráfica de cómo reparte L y R |

## 10. Metering
| Plug-in | Parámetros |
|---|---|
| **BPM Counter** | Cifra grande `000,0` · `:2`, `x2` |
| **Correlation Meter** | −1, 0, +1; barra de rojo a verde · vista Horizontal |
| **Level Meter** | Mode Peak · L y R, −60…6 dB · vista Horizontal |
| **Loudness Meter** | LUFS: columnas M, S, I, 6…−60 · LU Range, Integrated · Start, Reset · raya en −14 aprox. |
| **MultiMeter** | Pestañas Analyzer y Goniometer · Top +5 dB, Range 60 dB · Detection Left, Right, LRmax, ✓ Mono · Mode RMS Slow, RMS Fast, ✓ Peak · Analyzer Bands 63 · Return Rate 11,8 dB/s · Peak 2 s, Hold, Reset · a la derecha LUFS, L y R, Correlation; Level Peak & RMS |
| **Tuner** | Aguja −50…50 cents · 440,0 Hz · `M` para silenciar |

El **Return Rate de 11,8 dB/s** es la misma caída que se midió para los medidores en `animaciones.md`.

## 11. Modulation
| Plug-in | Parámetros |
|---|---|
| **Chorus** | Rate 0,5 Hz, Intensity 10 %, D-Mode Off, Mix 30 % |
| **Ensemble** | LFO 1 0,9 Hz y 16 %, LFO 2 3,8 Hz y 8 %, Random 2,0 Hz y 0 % · Voices 3, Stereo Spread 100 %, Phase −30 %, Volume Compensation 0,2 dB, Output Mix 100 % |
| **Flanger** | Sincronía, Rate 0,133 (0–20), Intensity 50, Feedback 67, Mix 50 |
| **Microphaser** | Rate 0,22 (0–10), Intensity 41, Feedback 37 |
| **Modulation Delay** | Mod Intensity 25 %, Time 50 % (de Flanger a Chorus), Feedback +15 % · De-Warble, Constant Mod, D-Mode Off · filtro 20 Hz–20 kHz · LFO 1 0,5/0,5, LFO 2 1,0/1,0, Mix 52/48, Link L&R, Phase +180° · Volume Mod 50 % · Output Mix 50 % |
| **Phaser** | Stages 12 (4–12), Ceiling 13200, Floor 550, Sweep Mode Squared · Rate 1 0,24, Rate 2 0,48, Phase +180°, Mix 90/10 · Level 50 %, Warmth Off, Low Cut 20, High Cut 20000 · Mix +50 % |
| **Ringshifter** | Freq Shift Single/Dual, Ring Mod OSC/Side Chain · Frequency −0,096 Hz, lin/exp · Delay 0 ms, Level 0, Feedback 0,63 · Stereo Width 0,80, Dry/Wet 0,62 · Env Follower: Sens, Attack, Decay · LFO: Symmetry, Smooth, Rate 2 Bars |
| **Rotor Cabinet** | Type Real Cabinet, Deflector On/Off, Mic Position Front/Rear · Mic Processing: Horn, Drum (Stereo Width), Balance · Motor: Acceleration, Max Rate, Motor Control Normal · Rotation Slow, Brake, Fast. Dibujo del mueble con los micrófonos |
| **Scanner Vibrato** | Type C0, V1, C1, V2, C2, V3, C3 · Depth · Stereo Phase 0–360 y Free · Rate Left y Right |
| **Spreader** | Rate 1,000 Hz (0,25–20) · Intensity 20 % · Channel Delay 0 Samples (0–250) · Mix 100 % |
| **Tremolo** | Rate 1/4 con botón de nota · Depth 100 % · Smoothing 100 % · Offset 0°, Symmetry 50 %, Phase 180° **que se arrastran sobre las ondas** de L (verde) y R (azul) |

## 12. Multi Effects
| Plug-in | Parámetros |
|---|---|
| **Beat Breaker** | Pestaña Time y otras cinco que solo llevan icono · dado · Length 4 Beats, De-click 50 %, Bypass Below Off, Mix 100 % · línea que se corta con marcas en cada parte · patrones Pattern Off, Custom, Half Time, Instant Triplet, Reverse End, Skip Around, Filter, Filter Res, Scratch Back, Pan Filter & Res, All Modes |
| **Phat FX** | Módulos: Bandpass (Classic, 20–20000 Hz, Low Res, Reject Mix, High Res), panel X/Y con destinos y Depth (BP Low Cut 75 %, BP High Cut −75 %), Filter LP 12dB Edgy, Distortion (Bit Crush 0 %, Sat 15 %, Vari Drive 5 %), Mod FX, Bass Enhancer Warm, Compressor Vintage VCA, Env Follower, LFO 1, LFO 2, Master (Limiter Soft Limiting, Input, Mix, Output) · abajo, el orden de los módulos, que se arrastra |
| **Remix FX** | Dos paneles XY (Filter con Cutoff y Resonance; Repeater con Rate y Mix), cada uno con candado · dos tiras verticales con icono de onda cuadrada y de onda curva, sin nombre · botones con icono de triángulo hacia atrás, disco y cuadrado; ajustes y Reset |
| **Step FX** | Mod FX, Delay LP+LoCut, Filter LP 24dB Edgy, Distortion, Reverb Hall, Master, panel X/Y · **Step Modulator** con tres filas (Rev Mix, Gate Mix, Pan), Custom, Depth, Rate, Swing, envolvente A 12,4 % H 20,0 % R 66,9 %, y 16 pasos que se pueden unir (4–5, 9–10) |

## 13. Pitch
| Plug-in | Parámetros |
|---|---|
| **Pitch Correction** | Root Note None, Scale/Chord Chromatic · teclado de una octava, Edit Scale y Bypass Notes, Bypass All · Show Pitch Input/Output · Correction ±100 cents · **Neural Pitch Detection** encendido, Pitch Range Normal (apagado con él) · Response 122 ms · Tolerance 10 Cent · Global Tuning, Reference 0 ct, Detune 0 ct |
| **Pitch Shifter** | Semi Tones 7 (±12) · Cents 0 (±50) · Mix 25 % · Timing Vocals, Delay 10,0 ms, Crossfade 1 % · Latency Comp Off · Stereo Link Normal/Invert |
| **Vocal Transformer** | Pitch 0 (±24) · Formant 0 (±24) · Robotize, Pitch Base A2, Tracking 0 % (−1, 0, 1, 2) · Mix 100 % |

**Response y Tolerance** son una buena idea para Flex: una deja pasar el portamento y la otra no toca lo que ya está casi afinado.

## 14. Reverb
| Plug-in | Parámetros |
|---|---|
| **ChromaVerb** | Gráfica animada con Damping EQ · tipo Room · Main y Details · Attack 0 %, Size 60, Density 60, Predelay 8 ms, Decay 1,10 s (0,3–100), Freeze · Distance 50 % · Dry 100, Wet 50. Gris claro y naranja |
| **EnVerb** | Dry Signal Delay 50, Predelay 10, Attack 20, Decay 10, Sustain 0 %, Hold 10, Release 20 ms · Density 100 %, Spread 100 (0–200) · High Cut 5000 (1k–12k), Crossover 500 (100–1k), Low Freq Level 0 (−100…12) · Dry 0, Wet 100 |
| **Quantec Room Simulator** | QRS o YardStick · Reverb Time 2,0 s, Freeze, Add, Clear, Enhance · Multiplier Low LIN, High 0,63x · Primary y Secondary · Room Size 10⁴ m³ · Dry Level 0 · 1st Reflection Delay 1 ms, Level Mute · Reverb Delay 1 ms, Level −6. Morado |
| **SilverVerb** | Predelay 20 (0–200), Reflectivity 20 %, Size 70 (10–200), Density/Time 100 %, Low Cut 410, High Cut 6000 · Modulation Rate 0,65 Hz, Phase 60°, Intensity 0,51 · Dry 90, Wet 35 |
| **Space Designer** | Sampled o Synthesized IR · Volume Env, Filter Env, Density Env, Output EQ · Init Level 10 %, Attack 0, Decay 2,30 s, LIN/EXP, End Level 0 % · Quality High, IR Offset, Reverse · Input, Predelay 12 ms, Length 2,30 s, Size 100 % (10–1000), X-Over 710 Hz (200–16k), Lo Spread 10, Hi Spread 100 % · Dry 0 dB, Wet −10 dB |

## 15. Specialized y Utility
| Plug-in | Parámetros |
|---|---|
| **Exciter** | Frequency 2000 Hz sobre la gráfica · Dry Signal On · Harmonics +10,6 % (0–200) · Color 1 o Color 2 |
| **SubBass** | High: Ratio 2, Center 130 Hz, Bandwidth 0,26 Oct · Low: Ratio 2, Center 100 Hz, Bandwidth 0,33 Oct · Freq. Mix 57 · Dry 100 %, Wet 110,0 % |
| **Gain** | Gain 0,0 dB (−96…24 aprox.) · Phase Invert L y R · Balance 0,0 % · Swap L/R · Mono |
| **I/O** | Output Volume 0 dB, Output None · Input None, Input Volume 0 dB · Latency Detection **Ping**, Latency Offset 0 sam · Dry/Wet 100 % · Format Stereo o Mid/Side. Sin gráfica propia |
| **Auto Sampler, Test Oscillator** | En el menú, **no abiertos** |

## 16. Instrumentos: el menú
Search | el actual ▸ | No Plug-in | Recent | categorías | Drum Machine Designer | AU Generators ▸, AU Instruments ▸

| Categoría | Instrumentos |
|---|---|
| Drums | Drum Kit Designer, Drum Synth, Ultrabeat (Drum Machine) |
| Sampler | Quick Sampler (Single Sample), Sample Alchemy, Sampler (Multi-Sample) |
| Studio Instruments | Studio Bass, Studio Horns, Studio Piano, Studio Strings |
| Synthesizer | Alchemy, EFM1 (FM Synth), ES E (Ensemble Synth), ES M (Monophonic Synth), ES P (Polyphonic Synth), ES1, ES2, EVOC 20 PS (Vocoder Synth), Retro Synth, Sculpture (Modeling Synth) |
| Utility | External Instrument, Klopfgeist, Test Oscillator |
| Vintage Keys | Vintage B3 Organ, Vintage Clav, Vintage Electric Piano, Vintage Mellotron |

De Drums, Sampler, Studio Instruments, Utility y Vintage Keys solo se ha visto el menú.

## 17. Sintetizadores

### Alchemy (`synth-alchemy`)
Vistas **Browse, Simple, Advanced**. Barra: preset, `‹ ›`, File, Save, Save As, Quality Great, Limiter, Vol.
- **Sources:** A Square, B Saw, C Square, D Saw - DC; cada una con Vol, Tune, Pan y mezcla de filtros F1/F2. Lateral: Global, A, B, C, D, Morph.
- **Filter:** dos (LP 24dB Edgy y LP 12dB Smooth) con Cutoff, Res, Drive, envío a FX Main; Par/Ser.
- **Master:** Vol, Pan, Coarse y Fine. **Voices:** All o A–D, Retrigger, Num 16, Priority Newest, Up-Bend-Down 2 y 2, Glide Rate/Time.
- **Modulation:** destino y filas con fuente (AHDSR 1, Velocity, Control 6), E, Depth y Smooth. Fuentes: LFO, AHDSR, MSEG, Sequencer, Env Follower, ModMap. AHDSR con Attack, Hold, Decay, Sustain, Release.
- **Perform, Arp, Effects.** Perform: 8 casillas de transformación (Big Synth Keys, Aggressive Detune Lead, Glass Mallet, Vintage Pad, Soft Keys, Vintage Synth Keys, Crunchy Pluck, Hollow Metallic Pad), 8 perillas, dos XY y ADSR. Octave, Rate, ModWheel, Snap Vol −4,11 dB.

### Retro Synth (`synth-retro-synth*`)
Cuatro motores, y **cada uno cambia la piel entera**: Analog y Sync negro con naranja, Table azul con verde, FM marrón con turquesa y rojo.

| Motor | Oscilador |
|---|---|
| Analog | Shape 1, Shape 2, Shape Modulation (LFO–Filter Env), Vibrato, Semitones, Cents, Mix |
| Sync | Igual, con **Sync** en lugar de Semitones y Cents, y Sync Modulation |
| Table | Shape 1 y 2 sobre Default Table, Modulation, Vibrato, Semitones, Cents, Mix |
| FM | Sliders FM, Harmonic, Inharmonic, Shape, Mix (Modulator–Carrier) · Vibrato, Modulation (LFO–Filter Env) |

- **Filter:** LP 24dB Lush, Cutoff 0,484, Res 0,00, Key · Filter FM, LFO, Env. **Amp:** Volume, Sine Level. **Effect:** Flanger, Mix, Rate.
- **Glide**, Mode All Osc, Time · **LFO** y **Vibrato** con cinco ondas, Rate 6,40 Hz, Sync, Wheel · **Filter Env:** A 0,40 ms, D 520 ms, S 0,76, R 270 ms, Vel · **Amp Env:** 0,40 ms, 520 ms, 0,76, 38,0 ms, Vel.
- **Settings** cambia la parte de abajo: Transpose None, Tune 0 c, Bend 2 s, Polyphony 16, Voice Detune 0,22, Stereo Spread 1,00, Unison 2 Voices · Mod Wheel to Filter Cutoff, Velocity to Wave Shape, Aftertouch to Filter Cutoff, 4 Foot to Filter Cutoff.

### ES2 (`synth-es2`)
- Poly, Mono, Legato, Voices 8, Unison · Osc Start Free, Flt Reset · Tune, Analog, CBD, Glide, Bend range 2/link.
- Tres osciladores con tono (±36), fino y rueda de ondas (1: con FM; 2: Sync y Ring; 3: Sync y Noise). Mezcla en un **triángulo**.
- Dos filtros: Blend, Cut, Res, Drive, FM; Lo, Hi, Peak, BR, BP en el primero; 12, 18, 24 dB, fat en el segundo; botón `series`.
- Volume, Sine Level, Distortion Soft/Hard y Tone · Chorus, Flanger, Phaser con Intensity y Speed · panel X/Y.
- **Matriz de 10 filas** Target, via, Source: Pitch123 ← LFO2 via ModWhl; Cut 1+2 ← Env2; Cut 1+2 ← Kybd. Alterna con Vector.
- LFO 1 (EG, Rate 5,900 Hz, poly) y LFO 2 (5,97 Hz, mono), siete ondas · Env 1, 2 y 3 (vol) · RND Int · Macro: Detune, Wave, Cutoff, Reso, Mod, Atk, Dec, Sus, Rel, Vol.

### Sculpture (`synth-sculpture`)
Modelado físico de una cuerda.
- Tres **Objects** con Strength, Timbre, Variation, VeloSens, Gate KeyOn/Always/KeyOff y Type: Impulse, Disturb2, Bouncing. Pickups A y B sobre la cuerda dibujada.
- **Material** en un panel XY entre Nylon, Wood, Steel y Glass (Inner Loss y Stiffness), con anillo Resolution, Media Loss y Tension Mod; Hide, Keyscale, Release.
- Glide Time 0,00 ms, Tune 0 cent, Warmth 0,010, Transpose, Voices 8, poly/mono/legato · Waveshaper SoftSat · Filter HiPass, LoPass, Peak, BndPass, Notch · Delay 1/8d · Body EQ Lo Mid Hi · ADSR, Level, Level Limiter.
- Abajo: LFO 1 y 2, Jitter, Vibrato, Velocity/Note On Rnd, Ctrl A y B · **Morph** XY con Randomize · Envelope 1 y 2 · MIDI Controller Assign.

### EVOC 20 PolySynth (`synth-evoc-20-ps`)
Vocoder con sinte propio. Analysis Input: Synthesizer. Poly, mono, legato, Voices 16, unison · Sidechain Analysis: Attack, Release, Freeze, Bands 10 · 80–8000 Hz, Lowest y Highest · Oscilador FM: Wave 1, Wave 2, FM Int, Ratio; Noise Level y Color; Cutoff, Resonance; Attack, Release; Tune, Analog, Glide, Bend Range 5 · Formant Stretch, Formant Shift, Resonance · Pitch LFO 32 Bars, Shift LFO 0,99 Hz · U/V Detection Off, Sensitivity, Level · Signal Syn, Ensemble, Level, Stereo Width.

### ES1 (`11-es1`)
Oscillator 4', 8', 16', 32', Wave, Mix, Sub · Filter Cutoff, Resonance, Drive, Key, 12/18/24 dB classic o fat, ADSR via Vel · Amplifier AGateR, ADSR, GateR, Level via Vel · Glide · LFO Wave, Rate 7,01 Hz, Int via Whl · Router: Pitch, Pulse Width, Mix, Cutoff, Resonance, Volume, Filter FM, LFO Amp · Mod Envelope · ADSR · Tune, Analog 30 %, Bender Range 2, Out Level −3,0 dB, Voices 16, Chorus Off.

### EFM1 (`synth-efm1`)
FM de dos operadores. Modulator: Harmonic 1, Fine, Wave · Carrier: Harmonic 0, Fine, Fixed · **FM** en el centro · Modulation Env y Volume Env (ADSR) · modulator pitch, fm depth · LFO Vib–FM, Rate · sub osc level, stereo detune, velocity, main level · Transpose −1 Oct, Tune 0 c, Unison, Voices 16, Glide 0,00 ms · Randomize 7 %.

### ES E, ES M, ES P
| | Controles |
|---|---|
| **ES E** (cuerdas) | Octava 4, 8, 16 · Wave, Vib/PWM, Speed · Cutoff, Resonance · AR Int, Velo Filter · Attack, Release · Volume, Velo Volume · Chorus I, Chorus II, Ensemble |
| **ES M** (bajo mono) | Octava 8, 16, 32 · Mix de sierra a cuadrada, Glide · Cutoff, Resonance · Filter: Int, Decay, Velo · Volume: Decay, Velo, Vol · Overdrive |
| **ES P** (polifónico) | Octava 4, 8, 16 · seis sliders de mezcla: triángulo, sierra, cuadrada, dos subs y Noise · Vib/Wah, Speed · Frequency, Resonance, seguimiento 1/3, 2/3, 3/3 · ADSR Int, Velo Filter · Volume, Velo Volume · ADSR · Chorus, Overdrive |

Los tres textos de ES E, ES M y ES P son pequeños en la captura: algún rótulo puede no ser literal.

## 18. MIDI FX
Solo visto el menú: Arpeggiator, Chord Trigger, Modifier, Modulator, Note Repeater, Randomizer, Scripter, Transposer, Velocity Processor | Record MIDI to Track Here. OpenLogic tiene la ranura, pero ninguno de estos plug-ins.
