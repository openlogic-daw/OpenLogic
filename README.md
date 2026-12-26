<div align="center">

<img src="ardour/gtk2_ardour/resources/OpenLogic-icon_256px.png" width="110" alt="Icono de OpenLogic">

# OpenLogic

**Un estudio de grabación para Windows con el aspecto y el flujo de Logic Pro, construido sobre Ardour**

![Basado en Ardour 9.11](https://img.shields.io/badge/BASADO_EN-ARDOUR_9.11-0a84ff?style=for-the-badge) ![Licencia GPL v2](https://img.shields.io/badge/LICENCIA-GPL_v2-3fb950?style=for-the-badge&logo=gnu&logoColor=white) ![Windows](https://img.shields.io/badge/SISTEMA-WINDOWS-0078d4?style=for-the-badge) ![C++17](https://img.shields.io/badge/C%2B%2B-17-00599c?style=for-the-badge&logo=cplusplus&logoColor=white) ![Estado: en desarrollo](https://img.shields.io/badge/ESTADO-EN_DESARROLLO-f97316?style=for-the-badge)

![VST2](https://img.shields.io/badge/VST2-8b5cf6?style=flat-square) ![VST3](https://img.shields.io/badge/VST3-a21caf?style=flat-square) ![LV2](https://img.shields.io/badge/LV2-0d9488?style=flat-square) ![MIDI](https://img.shields.io/badge/MIDI-ca8a04?style=flat-square)

[Capturas](#capturas) · [Qué incluye](#qué-incluye) · [Compilar](#compilar) · [Atajos](#atajos-básicos) · [Fallos conocidos](docs/fallos.md)

</div>

![Vista de pistas](docs/capturas/pistas.png)

## De qué trata

OpenLogic es una versión modificada de [Ardour](https://ardour.org), el estudio de grabación libre. Conserva su motor de audio y cambia la interfaz y la forma de trabajar para acercarse lo máximo posible a Logic Pro, que solo existe para Mac y iPad.

Es un proyecto personal y sigue en desarrollo. La interfaz está en inglés, con los mismos nombres que usa Logic.

## Capturas

**Piano Roll**

![Piano Roll](docs/capturas/piano-roll.png)

**Mixer**

![Mixer](docs/capturas/mixer.png)

**Step Sequencer**

![Step Sequencer](docs/capturas/step-sequencer.png)

**Channel EQ**

<img src="docs/capturas/channel-eq.png" width="620" alt="Channel EQ">

## Qué incluye

- **Pistas:** audio, instrumento y MIDI externo, con Track Stacks, automatización y pistas globales de tempo, compás y acordes.
- **Editores:** Piano Roll, Score, Step Sequencer y Smart Tempo.
- **Mezcla:** Mixer con tiras de canal, inspector, Smart Controls y Channel EQ de 8 bandas con analizador.
- **Grabación:** carpetas de tomas con Quick Swipe Comping, metrónomo y cuenta previa.
- **Live Loops:** rejilla de celdas con 16 escenas.
- **Session Players:** generador sencillo de batería, bajo y teclado que crea notas MIDI editables.
- **Interfaz:** menús de vidrio animados, Browser, List Editors, Note Pad y Bounce.
- **Plug-ins:** VST2, VST3 y LV2.

No incluye sonidos, loops ni instrumentos de Apple.

## Compilar

Hace falta Windows, `winget` y la unidad `O:` libre. La primera vez, el script instala MSYS2 y las bibliotecas; después solo recompila lo que cambió.

```powershell
.\compilar.ps1 -Abrir
```

MSYS2 se instala en `D:\msys64`. Para usar otra carpeta:

```powershell
.\compilar.ps1 -Msys 'C:\msys64' -Abrir
```

El programa queda en `OpenLogic\bin\OpenLogic.exe`.

## Atajos básicos

| Tecla | Acción |
|---|---|
| `Espacio` | Reproducir o parar |
| `R` | Grabar |
| `C` | Ciclo |
| `K` | Metrónomo |
| `X` | Mixer |
| `E` | Editores |
| `B` | Smart Controls |
| `I` | Inspector |
| `F` | Browser |
| `A` | Automatización |
| `Q` | Cuantizar |
| `Alt+B` | Live Loops |

La lista completa está en [docs/ardour-cambios.md](docs/ardour-cambios.md).

## Carpetas

| Carpeta | Contenido |
|---|---|
| [`ardour/`](ardour) | Código de Ardour 9.11 con las modificaciones; lo propio está sobre todo en `gtk2_ardour/logic_*` |
| [`maqueta/`](maqueta) | Maqueta web con la que se diseñó la interfaz |
| [`docs/`](docs) | Cambios, medidas, plan y fallos conocidos |
| [`herramientas/`](herramientas) | Scripts de compilación, iconos y medición |
| [`referencias/`](referencias) | Capturas usadas como guía |

## Licencia

Ardour se publica bajo la [GNU GPL v2](ardour/COPYING), y las modificaciones de OpenLogic siguen la misma licencia.

OpenLogic no está afiliado a Apple ni al proyecto Ardour. Logic Pro es una marca de Apple Inc.
