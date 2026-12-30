# Test Oscillator

Tonos, ruidos y barridos para probar. VST3, en `plugins/test-oscillator` (30-12-2026). Medido con 12 exportaciones de Logic Pro 13; capturas en `referencias/logic13-mac/test-oscillator/`.

**Estado:** instalado y probado dentro de OpenLogic (el seno). **Falta oírlo.**

**Ojo: suena siempre, también sin notas y con la reproducción parada, igual que en Logic.** Una nota solo cambia la frecuencia. Por eso el probador da un fallo con él: espera silencio al final.

## El sonido
- **Level** es el pico, también en los ruidos. **Dim** baja 18 dB.
- **Frecuencia:** al cambiar de nota llega en línea exponencial, con 21,5 ms de constante.
- **White Noise:** uniforme. **Pink Noise:** filtro de Paul Kellet, igualado en nivel.
- **Square** y **Needle:** con *Anti Aliased*, cada borde se suaviza con ocho muestras (`sinc · cos²`).
- **Sine Sweep:** lineal, o logarítmico `inicio · (fin/inicio)^t`. Con *Single*, cada pulsación del botón es un barrido; con *Continuous*, se repite mientras esté encendido.

## Comparado con Logic
| Onda | Resto, dB |
|---|---|
| Seno | −74 a −86 |
| Barridos | −40 a −100 |
| Cuadrada | −27 a −35; el pico en los bordes es algo menor (0,288 frente a 0,312) |
| Needle | la forma de cada pulso, −48; no casa al alinear tramos largos, por centésimas de afinación |
| Ruidos | por bandas, a menos de 0,4 dB (0,6 por debajo de 60 Hz) |

**Sin probar en Logic:** *Single* (no suena al exportar) y el botón *Decorrelated* con ruido blanco.
