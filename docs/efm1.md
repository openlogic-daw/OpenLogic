# EFM1

Sintetizador FM de dos operadores. VST3, en `plugins/efm1` (30-12-2026). Medido con 29 exportaciones de Logic Pro 13; capturas en `referencias/logic13-mac/efm1/`.

**Estado:** instalado y probado dentro de OpenLogic: se carga, suena, y el sonido de fábrica exportado se comparó con Logic. **Falta oírlo.** Mover perillas y guardar solo se probó con el probador.

## Ocho ondas del modulador son nuestras
**Modulator Wave** va de 0 a 9 y mezcla cada onda con la siguiente. La 0 es un seno y la 1, `Σ sen(h·x)/h²` con h impar: esas dos son iguales a las de Logic. De la 2 a la 9, Logic usa tablas de Apple, que no se copian; las nuestras son sumas de armónicos en `engine.cc`. **Con Wave por encima de 1 no suena como Logic.** De fábrica está en 0.

## El sonido, medido
- `salida = sen(portadora + I · modulador)`, con `I = 6,25π · (FM + envolvente · FM Amount · fuerza + LFO)²`. No se corta en 0: al pasar a negativo, vuelve a subir.
- **Harmonic y Fine** se suman: la frecuencia es `(Harmonic + Fine)` veces la nota. **Fixed:** esas veces 32,703 Hz, sin seguir la tecla.
- **Envolventes:** el ataque apunta a 1,1 y se corta en 1; Decay y Release quitan 20 dB en su tiempo. Sustain se guarda al cuadrado.
- **Fuerza:** en línea recta, para el volumen y para la envolvente de FM.
- **Modulator pitch:** `36 semitonos · Amount^2,7 · fuerza · (envolvente − Sustain)`. Con Sustain al máximo no hace nada.
- **LFO:** triángulo que empieza arriba con cada nota y avanza a escalones de 16 muestras. Hacia FM, `Amount²`; hacia Vib, `36 semitonos · Amount^2,7`.
- **Sub:** un seno una octava abajo, igual de alto al máximo.
- **Stereo Detune:** una voz a cada lado, con 2/3 de nivel: la mitad de las centésimas y además 0,0757 Hz por centésima.
- **Unison:** dos voces, izquierda (+0,3 centésimas) y derecha (−2,4), con 4/3 de nivel.
- **Glide:** en semitonos, 20 dB en su tiempo.

## Comparado con Logic
Onda contra onda; −30 dB es un 3 % de la señal:

| Ajuste | Resto, dB |
|---|---|
| Sin FM, portadora fija, sub, estéreo y Unison | −30 a −70 |
| FM a la mitad | −18 a −50 |
| FM al máximo | −8 a −41 |
| Ondas 0 a 1 | −26 a −60 |
| Vibrato y LFO a FM | −13 a −60 |
| Envolvente de tono a la mitad | −17 a −47 |
| Envolvente de tono al máximo | −6 a −43; el recorrido coincide, la fase no |
| Envolventes lentas y glide | −18 a −56 |
| **De fábrica, desde OpenLogic** | −22 a −58; mismo pico |

## Supuesto, por medir
Los modos Legato y Mono, y su nombre · Stereo Detune y Unison juntos · los topes de tiempos (5000 ms), LFO Rate (30 Hz) y Harmonic (48) · cuánto mueve cada control Randomize · la rueda a FM y la presión a vibrato · que Transpose no afecta a Fixed. **No están** MIDI Mono Mode ni elegir el controlador.

## La ventana
747 × 468 al 200 %. Los números tras el cristal se arrastran. Los controles de rueda, presión y Pitch Bend solo salen en la lista del programa.
