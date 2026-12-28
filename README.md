<div align="center">

<img src="docs/logo-github.png" width="136" alt="OpenLogic icon">

# OpenLogic

**A recording studio for Windows with the look and workflow of Logic Pro, built on Ardour**

![Based on Ardour 9.11](https://img.shields.io/badge/BASED_ON-ARDOUR_9.11-0a84ff?style=for-the-badge) ![GPL v2 license](https://img.shields.io/badge/LICENSE-GPL_v2-3fb950?style=for-the-badge&logo=gnu&logoColor=white) ![Windows](https://img.shields.io/badge/SYSTEM-WINDOWS-0078d4?style=for-the-badge) ![C++17](https://img.shields.io/badge/C%2B%2B-17-00599c?style=for-the-badge&logo=cplusplus&logoColor=white) ![Status: in development](https://img.shields.io/badge/STATUS-IN_DEVELOPMENT-f97316?style=for-the-badge)

![VST2](https://img.shields.io/badge/VST2-8b5cf6?style=flat-square) ![VST3](https://img.shields.io/badge/VST3-a21caf?style=flat-square) ![LV2](https://img.shields.io/badge/LV2-0d9488?style=flat-square) ![MIDI](https://img.shields.io/badge/MIDI-ca8a04?style=flat-square)

[![Join us on Discord](https://img.shields.io/badge/JOIN_US_ON_DISCORD-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/fYT4PQxzkA)

[What's New](#whats-new) · [Download for Windows](https://github.com/zuih01/OpenLogic/releases)

</div>

![Tracks view](docs/screenshots/tracks.png)

## What's New

**December 27, 2026**

- **ASIO and WASAPI:** lower latency than before. ASIO is used first when a driver is installed; OpenLogic does not include one. An audio interface with its own ASIO driver works best.
- **32-bit VST2 plug-ins** run in their own process.
- **Open Movie:** a video window that follows the playhead, with no external program.
- **Flex Time and Flex Pitch:** fix the timing and tuning of audio right in the editor.
- **Mixer:** sends, buses that create their own Aux, and Bounce in Place.
- **Library:** patches, instruments and SoundFonts.
- **VST:** plug-ins are found automatically at startup, with a new Plug-in Manager.
- **Its own Settings and Key Commands.** Changing the audio device no longer means stopping and starting it by hand.
- **Import** MusicXML and Final Cut Pro XML.
- **Optional Logic 11 look,** in *Settings ▸ View ▸ Appearance*.
- **Smoother:** 142 to 144 fps on a 144 Hz display while playing, scrolling and zooming.
- **Less Ardour:** its old windows were removed or replaced with Logic-style ones.

## Screenshots

**Mixer**

![Mixer](docs/screenshots/mixer.png)

**Piano Roll**

![Piano Roll](docs/screenshots/piano-roll.png)

**Flex Pitch**

![Flex Pitch](docs/screenshots/flex-pitch.png)

**Step Sequencer**

![Step Sequencer](docs/screenshots/step-sequencer.png)

**Browser**

![Browser](docs/screenshots/browser.png)

**Channel EQ**

<img src="docs/screenshots/channel-eq.png" width="620" alt="Channel EQ">

## License

The source code is under the [GNU GPL v2 or later](ardour/COPYING), the same as Ardour. The Windows builds include ASIO support made with the Steinberg ASIO SDK, so they are distributed under the [GNU GPL v3](ardour/COPYING.GPL3). ASIO is a trademark of Steinberg Media Technologies GmbH. OpenLogic is not affiliated with Apple or the Ardour project, and does not include any Apple sounds or instruments.
