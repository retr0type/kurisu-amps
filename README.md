# Kurisu

A one-stop-shop guitar amp sim built from my own tube amps, captured at home — so you don't have to reach for other plugins.

Two channels (Lead and Clean, each from its own capture of a real amp), a five-pedal pedalboard (Boost, Comp, Chorus, Delay, Reverb), per-channel input calibration, a built-in tuner and metronome, preset import/export, three switchable faceplates, and an English/Japanese UI.

Free. If it earns a place in your chain, you can support it here: https://ko-fi.com/kurisuamps

## Download

Grab the latest installer from the [Releases](https://github.com/retr0type/kurisu-amps/releases) page:

- **macOS:** `Kurisu-<version>.MacOS.Installer.pkg` — installs the standalone app, the VST3 and AU plugins, and both user manuals
- **Windows:** `Kurisu-<version>.Windows.Installer.exe` — installs the standalone app and the VST3 plugin

The user manuals (English / 日本語) are also attached to every release.

Kurisu is unsigned, so your OS will warn you the first time: on macOS, right-click the installer (or the app) → Open; on Windows, "More info" → "Run anyway." Run your session at 48 kHz, and calibrate both channels after installing — the manual walks you through it. On Windows, use your interface's own ASIO driver if it has one.

## Features

- **Two captured channels** — Lead and Clean, each a Neural Amp Modeler capture of a real tube amp, with the full amp control set (Gain, Low, Mid, High, Resonance, Presence, Master) as offsets from the captured settings
- **Pedalboard** — Boost, Comp, Chorus, Delay and Reverb, stompable from the UI or a MIDI foot controller (CC20–CC25; Program Change selects presets)
- **Calibration** — per-channel input calibration so the capture hears the level it was captured at, whatever your interface
- **Tuner and metronome** built in
- **Presets** — factory presets that can't be overwritten, your own user presets filed separately, import/export to share tones
- **Cabinet IRs** — a matched built-in IR, or load your own .wav files
- **Three skins** — Stealth Blackout, Seigaiha Indigo, Classic — picked on the About page
- **Update check** — open the About page and Kurisu tells you if a newer version is out (at most one anonymous check a day; nothing is ever downloaded automatically)
- **English / 日本語** UI throughout

## Building from source

Kurisu is a [JUCE](https://juce.com/) plugin (VST3 + AU + Standalone on macOS, VST3 + Standalone on Windows) built with CMake. Dependencies are **not** vendored in this repo — fetch them into `libs/` first, at exactly these versions:

| Dependency | Version | Where it goes |
|---|---|---|
| JUCE | tag `8.0.15` | `libs/JUCE` |
| NeuralAmpModelerCore | commit `98e6836298529c130241c3a54fc990a2c841f3ec` (with its Eigen + nlohmann submodules) | `libs/NeuralAmpModelerCore` |

```sh
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git libs/JUCE
git clone https://github.com/sdatkinson/NeuralAmpModelerCore.git libs/NeuralAmpModelerCore
git -C libs/NeuralAmpModelerCore checkout 98e6836298529c130241c3a54fc990a2c841f3ec
git -C libs/NeuralAmpModelerCore submodule update --init
```

### macOS

You need Xcode (or the Command Line Tools), CMake 3.24+, and — for the installer — nothing else: `pkgbuild`/`productbuild` ship with macOS.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
BUILD_DIR="$PWD/build" bash installers/build-mac-installer.sh
# -> dist/Kurisu-<version>.MacOS.Installer.pkg (its SHA-256 is printed at the end)
```

### Windows

You need Visual Studio 2022 (the C++ workload), CMake 3.24+, and [Inno Setup 6](https://jrsoftware.org/isinfo.php) for the installer.

```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DArtefacts=%CD%\build\Kurisu_artefacts\Release installers\Kurisu.iss
REM -> dist\Kurisu-<version>.Windows.Installer.exe
```

The GitHub Actions workflow in `.github/workflows/build.yml` runs exactly these steps on GitHub's runners — it is the reference if anything above is unclear.

## License

Kurisu is free software, licensed under the **GNU General Public License v3.0** — see [LICENSE](LICENSE).

Copyright (C) 2026 Chris Hale.

Built with JUCE (GPLv3) and the Neural Amp Modeler Core (MIT).
