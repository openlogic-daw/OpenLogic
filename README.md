<div align="center">

<img src="ardour/gtk2_ardour/resources/OpenLogic-icon_256px.png" width="110" alt="Icono de OpenLogic">

# OpenLogic

**Un estudio de grabación para Windows con el aspecto y el flujo de Logic Pro, construido sobre Ardour**

![Basado en Ardour 9.11](https://img.shields.io/badge/BASADO_EN-ARDOUR_9.11-0a84ff?style=for-the-badge) ![Licencia GPL v2](https://img.shields.io/badge/LICENCIA-GPL_v2-3fb950?style=for-the-badge&logo=gnu&logoColor=white) ![Windows](https://img.shields.io/badge/SISTEMA-WINDOWS-0078d4?style=for-the-badge) ![C++17](https://img.shields.io/badge/C%2B%2B-17-00599c?style=for-the-badge&logo=cplusplus&logoColor=white) ![Estado: en desarrollo](https://img.shields.io/badge/ESTADO-EN_DESARROLLO-f97316?style=for-the-badge)

![VST2](https://img.shields.io/badge/VST2-8b5cf6?style=flat-square) ![VST3](https://img.shields.io/badge/VST3-a21caf?style=flat-square) ![LV2](https://img.shields.io/badge/LV2-0d9488?style=flat-square) ![MIDI](https://img.shields.io/badge/MIDI-ca8a04?style=flat-square)

[Novedades](#novedades) · [Descargar](https://github.com/zuih01/OpenLogic/releases) · [Compilar](#compilar) · [Fallos conocidos](docs/fallos.md)

</div>

![Vista de pistas](docs/capturas/pistas.png)

## Novedades

**27 de diciembre de 2026**

- **Flex Time y Flex Pitch:** corrige el tiempo y la afinación del audio desde el editor.
- **Mixer:** envíos, buses que crean su Aux y Bounce in Place.
- **Library:** patches, instrumentos y SoundFonts.
- **VST:** se buscan solos al arrancar, con un Plug-in Manager nuevo.
- **Settings y Key Commands** propios. Cambiar de dispositivo de audio ya no pide parar y arrancar.
- **Importar** MusicXML y Final Cut Pro XML.
- **Aspecto Logic 11** opcional, en *Settings ▸ View ▸ Appearance*.
- **Más fluido:** entre 142 y 144 fps en un monitor de 144 Hz al reproducir, desplazar y hacer zoom.
- **Menos Ardour:** sus ventanas antiguas se han borrado o cambiado por otras al estilo de Logic.

Sigue en desarrollo: lo que falta está en [pendientes](docs/pendientes.md) y el detalle de cada cambio en [cambios](docs/ardour-cambios.md).

## Compilar

Hace falta Windows, `winget` y la unidad `O:` libre. La primera vez instala lo necesario en `D:\msys64`.

```powershell
.\compilar.ps1 -Abrir
```

## Licencia

[GNU GPL v2](ardour/COPYING), la misma de Ardour. OpenLogic no está afiliado a Apple ni al proyecto Ardour, y no incluye sonidos ni instrumentos de Apple.
