# Plug-ins VST3 de OpenLogic

Instrumentos propios, inspirados en los de Logic Pro 13. Se compilan sin OpenLogic y sirven en cualquier programa que abra VST3 en Windows de 64 bits.

| Instrumento | Estado |
|---|---|
| ES M | 0.1.0: probado en OpenLogic |
| ES P | 0.1.0: probado en OpenLogic, onda comparada con Logic |
| ES E | 0.1.0: probado en OpenLogic, onda comparada con Logic |
| ES1 | 0.1.0: probado en OpenLogic, onda comparada con Logic |
| Retro Synth | 0.1.0: probado en OpenLogic, onda comparada con Logic; Table lleva tablas propias |
| EFM1 | 0.1.0: probado en OpenLogic, onda comparada con Logic; ocho ondas del modulador son propias |
| Klopfgeist | 0.1.0: probado en OpenLogic, onda comparada con Logic |
| Test Oscillator | 0.1.0: probado en OpenLogic, onda comparada con Logic. Suena siempre, sin notas |
| Vintage Electric Piano | 0.1.0: probado en OpenLogic; sus 19 modelos, a 1–4,6 dB de Logic |
| Vintage Clav | 0.1.0: probado en OpenLogic; 7 modelos comparados con Logic y 7 a criterio |
| Vintage B3 | 0.1.0: probado en OpenLogic, comparado con Logic |
| ES2 | 0.1.0: probado en OpenLogic; comparado solo el sonido de fábrica; ondas digitales propias |
| EVOC 20 PolySynth | 0.1.0: igual que ES2. Tiene entrada lateral |
| Drum Synth | 0.1.0: probado en OpenLogic; 4 de 24 comparados con Logic |
| Edowave SST-282 (`big-dipper`) | 0.1.0: efecto, reverb y delay de taps. Probado en OpenLogic. Ver `docs/big-dipper.md` |

**Compilar:** `./compilar.sh es-m` desde Git Bash o MSYS2 (UCRT64). Queda en `build/ES M.vst3`. No necesita JUCE ni bibliotecas aparte.

**Probar sin un DAW:** `./compilar.sh probador` y `build/probador.exe "build/ES M.vst3/Contents/x86_64-win/ES M.vst3" salida.f32 ventana.bmp 1.33`. Toca notas, guarda y recupera el estado, mueve una perilla y fotografía la ventana.

**Comparar con Logic:** `notes=archivo` toca las notas de un texto (segundo, duración, tecla y fuerza en cada línea) y guarda los dos canales.

**Uno nuevo:** una carpeta con su sonido y un `plugin.cc` que define `about`, `make_sound`, `spots` y `paint` (ver `comun/plugin.h`). De las interfaces VST3 y la ventana se encarga `comun/`: `gear.h` monta la ventana a partir de una lista de piezas, `fx.h` tiene los efectos y `digital.h` las ondas. Las piezas de sonido comunes están en `ardour/libs/plugins/logic-dsp`.

**Licencia:** GPL versión 3, porque usa las interfaces VST3 de Steinberg con esa licencia.
