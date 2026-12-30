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
| Big Dipper | 0.1.0: efecto, reverb y delay de taps. Probado en OpenLogic. Ver `docs/big-dipper.md` |

**Compilar:** `./compilar.sh es-m` desde Git Bash o MSYS2 (UCRT64). Queda en `build/ES M.vst3`. No necesita JUCE ni bibliotecas aparte.

**Probar sin un DAW:** `./compilar.sh probador` y `build/probador.exe "build/ES M.vst3/Contents/x86_64-win/ES M.vst3" salida.f32 ventana.bmp 1.33`. Toca notas, guarda y recupera el estado, mueve una perilla y fotografía la ventana.

**Uno nuevo:** una carpeta con su sonido y un `plugin.cc` que define `about`, `make_sound`, `spots` y `paint` (ver `comun/plugin.h`). De las interfaces VST3 y la ventana se encarga `comun/`. Las piezas de sonido comunes están en `ardour/libs/plugins/logic-dsp`.

**Licencia:** GPL versión 3, porque usa las interfaces VST3 de Steinberg con esa licencia.
