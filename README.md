# Swarana

A sampled and physically modelled **tanpura** plugin for Hindustani and Carnatic musicians, producers and practice. An endless, evolving drone with any swara tuning, built by Sanjay Ramakrishnan.

Formats: **AU, VST3 and Standalone** (macOS 10.13+, universal Intel and Apple silicon) and **VST3 and Standalone** (Windows 10/11, x64).

## Screenshots
![Swarana main page](docs/screenshots/main.png)

| Tuning presets (Hindustani) | Tuning presets (Carnatic) |
|---|---|
| ![Hindustani presets](docs/screenshots/presets-hindustani.png) | ![Carnatic presets](docs/screenshots/presets-carnatic.png) |

| Advanced settings | Advanced settings (scrolled) |
|---|---|
| ![Advanced settings](docs/screenshots/advanced-1.png) | ![Advanced settings, scrolled](docs/screenshots/advanced-2.png) |

## Download
Installers are on the [Releases](../../releases) page. This repository holds the source only.

Swarana is not code-signed (signing certificates cost money, and this is a free, open-source project), so macOS and Windows will warn that the installer is from an unidentified developer. This is expected. The warning appears because the installer isn't signed, not because anything is wrong with it. Here is how to get past it:

**macOS**
1. Download `Swarana-<version>-macOS.pkg` from Releases.
2. Don't double-click it. **Right-click** (or Control-click) the file and choose **Open**, then click **Open** again in the dialog.
3. If you only see "cannot be opened" with no Open button: open **System Settings > Privacy & Security**, scroll down to the message about Swarana and click **Open Anyway** (on older macOS: **System Preferences > Security & Privacy > General > Open Anyway**).
4. In the installer, choose the AU, VST3 and/or Standalone app.

**Windows**
1. Download `Swarana-<version>-Windows-Setup.exe` from Releases.
2. When "Windows protected your PC" (SmartScreen) appears, click **More info**, then **Run anyway**.
3. If your browser blocks the download, choose **Keep** from its download menu.

After installing, rescan plugins in your DAW. The AU identifies as `aumu Tanp Sanj` (check with `auval -v aumu Tanp Sanj`).

## What it does
* Up to 6 strings. Each string: swara (Sa ... Ni, komal/teevra, or Off) x octave (Ati-Mandra, Mandra, Madhya, Tara) + fine cents + level.
  Any of Sa Pa Sa Sa / Sa Ma Sa Sa / Sa Ni Sa Sa / Sa Teevra Ma Sa Sa / Sa Sa Sa Sa ... is just a setting; 8 presets included.
* Sa: any of 12 notes (with Safed/Kali names), 5 octaves, +-100 ct fine, A4 reference. Optional "Sa follows MIDI".
* Intonation: Just (5-limit), Equal, Pythagorean.
* Endless cycle: re-plucks forever (Free Run) or while a MIDI note is held (MIDI Gate) with release tail.
  Cycle length, gap, order (traditional / reverse / ping-pong / random), humanize.
* Sound: pluck strength/position, brightness, sustain (T60), jivari buzz + swell, body, width, reverb.
* Preset browser (top of the front panel): 114 tunings in 6 categories - 4/3/2-string Sa X Sa Sa for every swara, X in Madhya, Deep (adds Ati-Mandra Sa), and all 55 five-string Sa X Y Sa Sa pairs. Shows "Custom tuning" when strings are edited.
* Front panel: Pitch (Sa note), Volume, Tanpura Mode (Deep / Classic / Bright), Tonic read-out (Sa Hz + string pitches), stereo L/R meter in the top-left corner and a gear icon (opens the Advanced page) in the top-right (octave and all other controls on the Advanced page). "Advanced" shows everything.

## Layout
```
Source/TanpuraEngine.h   JUCE-free DSP engine (waveguide strings, jivari, scheduler, tuning tables)
Source/Plugin*.{h,cpp}   processor + Advanced panel;  Source/Swarana*  front panel
Tests/                   render_test (offline WAVs), processor_test (headless wiring/MIDI checks), sample_test
Assets/                  artwork, icons and the encoded sample bank (swarana_bank.bin)
```

## Build from source
Requires CMake 3.22+ and Xcode (macOS) or Visual Studio 2022 (Windows). JUCE 8.0.4 is fetched automatically.

macOS (universal AU + VST3 + Standalone):

    cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13
    cmake --build build --config Release
    ./scripts/make_installer_mac.sh      # optional: builds dist/Swarana-<version>-macOS.pkg

Plugins are copied to `~/Library/Audio/Plug-Ins` after the build. Build from a path without an apostrophe (the Xcode generator can't handle one).

Windows (VST3 + Standalone):

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release

The Windows installer is built with Inno Setup from `installer/Swarana.iss`. A GitHub Actions workflow (`.github/workflows/build.yml`) builds both installers when a `v*` tag is pushed.

Optional macOS signing and notarisation: set `APP_SIGN_ID`, `INSTALLER_SIGN_ID` and `NOTARY_PROFILE` before running `scripts/make_installer_mac.sh`.

## Tests
    cmake --build build --target processor_test render_test sample_test

## Licence
Copyright (C) 2026 Sanjay Ramakrishnan. Swarana is released under the **GNU Affero General Public License v3.0** (see `LICENSE`). It is built with [JUCE](https://juce.com), used under its AGPLv3 option.
