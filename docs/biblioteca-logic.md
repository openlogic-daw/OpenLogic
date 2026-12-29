# La biblioteca de sonidos de Logic

Estudiada el 28-12-2026 en `Documentos\Logic-Pro-Library-bundle` y comparada con el Logic del Mac emulado. **Los archivos son de Apple: no van al repositorio ni a los paquetes de OpenLogic.**

## Qué hay
| Paquete | Tipo | Loops | One-shots |
|---|---|---|---|
| Eko Soul | Afrobeats | 382 | 151 |
| Step Reflex | Modern Garage | 557 | 210 |
| Dancefloor Rush | Drum and Bass | 412 | 187 |
| Modular Melodies | Sintetizadores | 257 | – |
| Vox Melodics | Voces | 485 | – |
| 8-Bit Legends | Chiptune | 279 | 134 |
| Beat Tape | Hip Hop | 244 | 114 |
| Vintage Breaks | Breakbeat | 100 | – |
| Ultimate 808s | Hip Hop | 55 | 366 |
| Gozadera Latina | Pop reguetón | 322 | 23 |
| Alpha Waves | Ambiental moderno | 149 | 8 |
| Prismatica | Nu-Disco | 278 | 79 |
| Sergio George | Productor | 429 | 108 |
| Hardwell | Productor | 411 | 99 |
| Vintage Mellotron | Sintetizador | – | – |
| Hip Hop Essentials | Básicos | 569 | 537 |

Un archivo puede estar en varios paquetes, así que las columnas suman más que los totales.

**Cuadra con Logic:** los mismos 16 instalados, 5,14 GB, 6743 loops y one-shots, y 2441 patches (2173 instrumentos y 268 efectos).

## Dónde está cada cosa
- **De qué paquete es:** `Application Support/Package Definitions/*.plist` (lista de propiedades binaria): `Bundle Name`, `InstalledSize` y `FileChecks`, con sus archivos.
- **La carpeta no lo dice:** *Hip Hop Essentials* tiene loops dentro de `Vision and Verse`, `TRAKGIRL` y otras.
- `Patches/Audio/Aux` se llama `_Aux` aquí: Windows no admite ese nombre.
- **Etiquetas** (instrumento, género, tipo): lista de propiedades archivada en el bloque `uuid 04072018…` (CAF) o `adLD` (AIFF). Solo los que llevan `Sample` en *Content Type* son one-shots del explorador; el resto son piezas de instrumentos.
- **Tiempos y tonalidad** de un loop: bloque `uuid 29819273…`, pares de textos.

## Formatos
- Loops: AAC (unos 2 de cada 3), ALAC y algún PCM, en CAF. AAC lleva 2112 muestras de silencio delante, que se quitan.
- libsndfile falla con ALAC si hay bloques extra (uno de cada cinco: no abre, sale mudo o cortado), con `info` de 4 bytes en PCM y con `APPL` largos en AIFF. Una copia solo con los bloques necesarios se lee bien.
- Las copias van a la caché (`sounds`), y se vacía si pasa de 1 GB.
