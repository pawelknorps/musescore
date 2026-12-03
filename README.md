# MuseScore Realtime (Unofficial AI-Assisted Community Fork)

> **Important Notice:** This is an unofficial, experimental hobbyist fork of **MuseScore Studio 4.7**, **coded with the assistance of AI**. It was created for personal use and is shared **"AS IS"**. This project is **not** affiliated with, endorsed by, or maintained by Muse Group or the official MuseScore development team.

## About This Fork

* **Coded with AI:** The Real-time MIDI Recording feature and its UI additions in this fork were designed and coded using AI tools.
* **Purpose:** This build adds **Real-time MIDI Recording** (live performance recording to the score's metronome with automatic quantization, two-staff hand split point, eighth/quarter-note triplets, polyphonic voices, and audio latency compensation)—a feature that is currently unavailable in official MuseScore 4.7 and is not on the active roadmap.
* **Respect for Official MuseScore:** This project is in no way intended to replace or compete with the official **MuseScore Studio**, which the author deeply admires and uses daily, with great appreciation for the hard work of the MuseScore developers.
* **Hobbyist Project:** Created purely as a personal hobby project to meet the author's own musical workflow needs. If other musicians find it useful, that will be a great joy.
* **No Warranty & No Maintenance Commitment:** This software is provided **"AS IS"**, without warranty of any kind. There is no guarantee that the application or the Real-time MIDI Recording feature will work without bugs in every setup, and the author makes no commitment to provide ongoing updates, bug fixes, or support.

## Quick Start: Real-time MIDI Recording

1. Connect your MIDI keyboard and select it in **Edit → Preferences → I/O** (macOS: **MuseScore → Preferences → I/O**).
2. Place the cursor on the starting measure/beat and press **`Shift + R`** (or click the **Record** button on the playback toolbar). The metronome will play a **1-measure count-in** before recording begins.
3. Press **`Shift + R`** again or hit **`Space`** to stop recording, choose your quantization grid, split point, triplet option, and latency compensation, and click **Apply & Write Notes**.
> **Voice Recording Modes (Polyphony & Overdub):**
In the quantization dialog, you can choose between four **Voice mode** options:
- **Auto polyphony (up to 2 voices per staff):** Automatically separates simultaneous notes with different rhythms into Voice 1 (stems up) and Voice 2 (stems down) independently on each staff.
- **Chords only (1 voice per staff):** Writes all recorded notes on each staff as block chords into its main voice without splitting into a second voice (works great together with Hand split point for two-hand piano chords).
- **Overdub into Voice 2 / Voice 3 (keep existing voices):** Allows multi-pass polyphonic recording (e.g., Bach suites or fugues). Record Voice 1 first, rewind the cursor, and record Voice 2 (and Voice 3) on top while listening to the previously recorded voices in playback. Selecting Overdub automatically sets **Hand split point** to the active staff only to keep voices clean.

**Windows Notes (Antivirus & MuseSounds):**
- **Antivirus / SmartScreen Warning:** Because this is an unofficial community build without a commercial code-signing certificate, Windows SmartScreen or third-party antivirus software (such as Avast/AVG) may flag `MuseScore4.exe` as an unknown file. You can safely restore it and add an exception for the extracted folder.
- **MuseSounds Notice:** Official **MuseSounds** libraries require an officially signed Muse Group binary and will show *"MuseSounds could not be loaded"* on custom forks. Simply dismiss the dialog — built-in **MS Basic** SoundFonts and **VST3** instruments work out of the box.

**Low-Latency Audio Tip:** If you use an external USB/FireWire audio interface and notice sluggish response while playing along with the metronome, lower the **Buffer size** to **256** (or **128**) samples in **Edit → Preferences → I/O** as well as in your audio driver/server settings (e.g., ASIO, CoreAudio, or PipeWire), and adjust the **Audio latency compensation [ms]** value in the quantization dialog if needed.


## Instalation Tip
> **macOS Users:** Because these test builds are not notarized with an Apple Developer certificate, on first launch **Right-click (or Control-click) the app → Open** to bypass Gatekeeper.

## License

This fork remains licensed under the **GNU General Public License v3.0 (GPL-3.0)**, identical to the upstream MuseScore Studio project. See [LICENSE.txt](LICENSE.txt) for details.

# ![MuseScore Studio](share/icons/musescore_logo_full.png)

Music notation and composition software

[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0.en.html)
[![Coverage](https://s3.us-east-1.amazonaws.com/extensions.musescore.org/test/code_coverage/coverage_badge.svg?)](https://github.com/musescore/MuseScore/actions/workflows/check_unit_tests.yml)

MuseScore Studio is an open source and free music notation software. For support, contribution, and bug reports visit MuseScore.org. Fork and make pull requests!

## Features

- WYSIWYG design, notes are entered on a "virtual notepaper"
- TrueType font(s) for printing & display allows for high quality scaling to all sizes
- Easy & fast note entry
- Many editing functions
- MusicXML import/export
- MIDI (SMF) import/export
- MEI import/export
- MuseData import
- MIDI input for note entry
- Integrated sequencer and software synthesizer to play the score
- Print or create PDF files

## More info

- [MuseScore Homepage](https://musescore.org)
- [MuseScore Git workflow instructions](https://musescore.org/en/developers-handbook/git-workflow)
- [How to compile MuseScore?](https://github.com/musescore/MuseScore/wiki/Set-up-developer-environment)

## License

MuseScore Studio is licensed under GPL version 3.0. See [license file](https://github.com/musescore/MuseScore/blob/master/LICENSE.txt) in the same directory.

## Packages

See [Code Structure on Wiki](https://github.com/musescore/MuseScore/wiki/CodeStructure)

## Building

**Read the [Compilation section](https://github.com/musescore/MuseScore/wiki/Set-up-developer-environment) of the [MuseScore Wiki](https://github.com/musescore/MuseScore/wiki) for a complete build walkthrough and a list of dependencies.**

### Getting sources

If using git to download repo of entire code history, type:

    git clone https://github.com/musescore/MuseScore.git
    cd MuseScore

Otherwise, you can just download the latest source release tarball from the [Releases page](https://github.com/musescore/MuseScore/releases), and then from your download directory type:

    tar xzf MuseScore-x.x.x.tar.gz
    cd MuseScore-x.x.x

### Release Build

To compile MuseScore Studio for release, type:

    cmake -P build.cmake -DCMAKE_BUILD_TYPE=Release

If something goes wrong, append the word "clean" to the above command to delete the build subdirectory:

    cmake -P build.cmake -DCMAKE_BUILD_TYPE=Release clean

Then try running the first command again.

### Running

To start MuseScore Studio, type:

    cmake -P build.cmake -DCMAKE_BUILD_TYPE=Release run

Or run the compiled executable directly.

### Debug Build

A debug version can be built and run by replacing `-DCMAKE_BUILD_TYPE=Release`
with `-DCMAKE_BUILD_TYPE=Debug` in the above commands.

If you omit the `-DCMAKE_BUILD_TYPE` option entirely then `RelWithDebInfo` is
used by default, as it provides a useful compromise between Release and Debug.

### Testing

See the [Unit tests section](https://github.com/musescore/MuseScore/wiki/Unit-tests) of the [MuseScore Wiki](https://github.com/musescore/MuseScore/wiki) for instructions on how to run the test suite.

### Code Formatting

Run `./hooks/install.sh` to install a pre-commit hook that will format your staged files. Requires that you install `uncrustify`.

If you have problems, please report them. To uninstall, run `./hooks/uninstall.sh`.
