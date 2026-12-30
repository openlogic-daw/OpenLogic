

# What is OpenLogic?

[![Latest version](https://img.shields.io/github/v/release/openlogic-daw/OpenLogic?include_prereleases&label=version&color=F1833F)](https://github.com/openlogic-daw/OpenLogic/releases)
[![Windows, 64-bit](https://img.shields.io/badge/windows-64--bit-4A5FD0)](https://github.com/openlogic-daw/OpenLogic/releases)
[![Based on Ardour 9.11](https://img.shields.io/badge/based_on-ardour_9.11-8C9EFF)](https://ardour.org/)
[![Discord](https://img.shields.io/badge/discord-join-5865F2?logo=discord&logoColor=white)](https://discord.gg/fYT4PQxzkA)

**OpenLogic** is a free recording studio for Windows with the look and workflow of Logic Pro, built on Ardour. It is an alpha, still in development.

**[Download for Windows](https://github.com/openlogic-daw/OpenLogic/releases)** · [Features](#features) · [Screenshots](#screenshots) · [Known issues](#known-issues)

![Tracks view of a song with fifteen tracks, playing](docs/screenshots/tracks.png)

## Features

<table>
  <tr>
    <td width="33%" valign="top"><img src="docs/readme/mic.png" alt=""><br><b>Record</b><br>Voice and instruments, through ASIO or WASAPI.</td>
    <td width="33%" valign="top"><img src="docs/readme/teclas.png" alt=""><br><b>Write</b><br>MIDI notes in the Piano Roll.</td>
    <td width="33%" valign="top"><img src="docs/readme/faders.png" alt=""><br><b>Mix</b><br>Sends, buses, Track Stacks and Bounce in Place.</td>
  </tr>
  <tr>
    <td valign="top"><img src="docs/readme/perilla.png" alt=""><br><b>Plug-ins</b><br>VST2, VST3 and LV2, found at startup. 32-bit VST2 works too.</td>
    <td valign="top"><img src="docs/readme/onda.png" alt=""><br><b>Flex</b><br>Fix the timing and tuning of audio with Flex Time and Flex Pitch.</td>
    <td valign="top"><img src="docs/readme/pads.png" alt=""><br><b>Step Sequencer</b><br>Beats, step by step.</td>
  </tr>
</table>

Also included:

* Logic projects (`.logicx`): import and export, with the mix, automation and Flex.
* ARA 2 for VST3 plug-ins, and VCA faders.
* A Library with patches, instruments and SoundFonts.
* Open Movie: a video window that follows the playhead.
* Freeze and Track Alternatives.
* MusicXML and Final Cut Pro XML import.
* An optional Logic 11 look, in *Settings ▸ View ▸ Appearance*.

## Screenshots

**Mixer**

![Mixer with the levels of every channel](docs/screenshots/mixer.png)

**Piano Roll**

![Piano Roll with the notes of a piano track](docs/screenshots/piano-roll.png)

**Flex Pitch**

![Flex Pitch with the notes of a vocal track](docs/screenshots/flex-pitch.png)

**Step Sequencer**

![Step Sequencer with a 64-step drum pattern](docs/screenshots/step-sequencer.png)

## Install

1. Download `OpenLogic-Setup.exe` from [Releases](https://github.com/openlogic-daw/OpenLogic/releases) and open it.
2. Choose whether OpenLogic looks for new versions by itself. You can change it later in *Settings ▸ General ▸ Updates*.

There is also a `.zip` that needs no installation: extract all of it and open `OpenLogic.exe`, in the `OpenLogic\bin` folder.

SmartScreen may show a warning, because the program is not signed.

## Known issues

* **Recordings can land late with WASAPI:** 56 ms on our test computer. Correct it with *Recording Delay*, in *Settings ▸ Audio*.
* **FL Studio ASIO can record noise.** Choose Windows WASAPI in *Settings ▸ Audio ▸ Audio Driver*.
* **ASIO has not been tested with a hardware audio interface yet.**

Found something else? [Open an issue](https://github.com/openlogic-daw/OpenLogic/issues/new) or tell us on [Discord](https://discord.gg/fYT4PQxzkA).

## Credits

OpenLogic is developed by [Edowave](https://edowave.org/openlogic). It is based on [Ardour](https://ardour.org/) 9.11, by Paul Davis and its contributors.

## License

The source code is under the [GNU GPL v2 or later](ardour/COPYING), the same as Ardour. The Windows builds include ASIO support made with the Steinberg ASIO SDK, so they are distributed under the [GNU GPL v3](ardour/COPYING.GPL3).

OpenLogic is not affiliated with Apple or the Ardour project, and does not include any Apple sounds or instruments. Logic Pro is a trademark of Apple Inc. ASIO is a trademark of Steinberg Media Technologies GmbH.
