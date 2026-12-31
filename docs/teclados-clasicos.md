# Vintage Electric Piano, Vintage Clav y Vintage B3

Los tres en VST3, en `plugins/electric-piano`, `plugins/clav` y `plugins/b3` (30-12-2026). Capturas en `referencias/logic13-mac/vintage-keys/`.

**Estado:** instalados y probados dentro de OpenLogic 0.6.0: se cargan, suenan y se exportan. **Falta oírlos.** Las ventanas y sus menús solo se probaron con el probador.

**Cómo se comparó:** ocho notas (Do 3 a tres fuerzas; Do 1, 2, 4, 5 y 6) exportadas de Logic y de aquí. La cifra es la diferencia mediana de nivel, por bandas y en cuatro momentos de cada nota. No es onda contra onda, como en los ES: aquí no se intentó casar la fase.

## Electric Piano
Una lámina que vibra (un seno que se apaga) ante una pastilla que no oye en línea recta: `1 / (1 + (x − o)²)^p`, y sale su derivada. Por eso el armónico *n* se apaga *n* veces más rápido y una nota suave es casi un seno, igual que en Logic. Los 19 modelos son los mismos con otros 13 números (`models.h`).

| | Diferencia con Logic |
|---|---|
| Suitcase Mark I, Stage Mark II Hard, Electra Piano, Wurlitzer Soft | 1,0 a 1,6 dB |
| Otros 11 | 2,0 a 3,3 dB |
| Wurlitzer Funk, Metal Piano, Stage Mark II | 3,4 a 4,6 dB |
| De fábrica, exportado desde OpenLogic (sin trémolo) | 3,2 dB |

- Los graves van a la izquierda: 11 dB en Do 1, 6 en Do 2, −12 en Do 6.
- **Supuesto:** EQ, Drive I y II, Chorus, Phaser y Tremolo, los recorridos de todos los controles, Tine Bell y Damper Noise. *Delay Pianissimo* y *Fortissimo* no están.

## Clav
Cuerda sumada tono a tono, hasta 72. **Suena una octava por debajo de la tecla.**
- **Pastillas:** `sen(π · h · p)`, con `p = (100 − posición) · 0,0104`. La inferior cae en 1/4 de la cuerda y la superior en 1/16.
- **Interruptores:** A‑C, inferior; B‑C, superior; B‑D, las dos sumadas. A‑D (una contra otra) es una suposición.
- **Filtros:** paso alto de 12 dB: Brilliant 780 Hz, Treble 418, Medium 265, Soft 219. Sin ninguno, la cuerda entera.
- **Modelos medidos:** Classic I (2,0 dB de fábrica), Classic II 3,1, Funktone 3,5, Belltone 3,9, Harpsitone II 4,2, Harpsitone I 4,7, Dulcitone 5,6.
- **Modelos sin medir, a criterio:** Mellotone, Plectratone I y II, Sitartone, Vintage I y II, Woodtone.
- **Supuesto:** todos los efectos y el alcance de los controles de Details. No están FX Order ni MIDI Mono Mode.

## B3
91 ruedas que no paran y nueve contactos por tecla.
- **Tiradores,** en dB desde el 8: 6 = −8,5; 5 = −11,5; 3 = −23,5; 2 = −29. El resto, interpolado.
- Por debajo de 65,4 Hz sube una octava; por encima de la rueda 91, baja.
- **Percusión:** 20 dB en el tiempo que marca Fast o Slow. Solo suena en la primera tecla.
- **Contactos:** se cierran a lo largo de 20 ms, menos cuanto más fuerte se toca; se abren en 22.
- **Vibrato:** 6,85 Hz. **Altavoz:** 0,73 Hz en Slow.

| | Diferencia con Logic |
|---|---|
| Sin efectos | 1,6 dB |
| Con vibrato C3 | 3,0 dB |
| De fábrica, desde OpenLogic | 3,5 dB |

- **No están:** teclas de preajuste, Morph, elegir canal MIDI de cada teclado, los otros altavoces y micrófonos, Motor Control, Ultra Bass y Extended Bass. En su lugar, el modo Split reparte un solo teclado.
- *Percussion Mode* y *Dry Level* solo están en la lista del programa y **todavía no hacen nada**. **Supuesto:** reverb, EQ, wah, tipos de distorsión y el altavoz al frenar y acelerar.
