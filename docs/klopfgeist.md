# Klopfgeist

El clic del metrónomo de Logic. VST3, en `plugins/klopfgeist` (30-12-2026). Medido con 12 exportaciones de Logic Pro 13; captura en `referencias/logic13-mac/klopfgeist/`.

**Estado:** instalado y probado dentro de OpenLogic. **Falta oírlo.** El metrónomo de OpenLogic sigue usando su propio sonido: no está conectado a este.

## El sonido
Un filtro que resuena (el de Chamberlin) y un golpe que lo hace sonar.

- `f = 0,9988 · 2 sen(π · Hz / fs)`; el golpe entra en la banda con 0,7.
- **Tonality** decide cuánto pierde: `q = 0,01 + 1,39 · u(2 − u)`, con `u = (1 − Tonality)³`. Al 0 es un golpe seco; al 1, una nota con Q de 100.
- **Damp:** al soltar, `q` pasa a la de `Tonality · (1 − Damp)`. Medido con Tonality al 1; para otros valores es una suposición.
- **Level via Vel:** `mínimo + (máximo − mínimo) · fuerza²`.

**Comparado, onda contra onda:** de −40 a −92 dB en los primeros 20 ms, que es casi todo el sonido. Con Tonality alta se separa después por una diferencia de afinación de centésimas: −13 dB al medio segundo en la nota más aguda, −49 en la más grave.

**Supuesto:** Pitch Bend de 2 semitonos, que en modo Mono la nota nueva corte la anterior, y que la luz de la esquina no hace nada.
