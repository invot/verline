# verline

A reverse echo for Windows and macOS, built with the charcoal and pastel visual
language of its sibling plugins. VST3 and standalone, plus an AU on macOS for
Logic and GarageBand, in one small C++20/JUCE project.

Instead of repeating audio forwards, verline captures a short piece, turns it
around, and plays it back backwards. Time sets the length of each reversed
piece, Feedback folds the reversed echo back in for further repeats, and Mix and
Output finish the sound. Three starting points: Subtle, Backwards, Infinite.

![Interface](docs/screenshots/verline.png)

## Controls

| Control | What it does |
| --- | --- |
| Time | Length of each reversed piece, 30 ms to 2 s |
| Feedback | How much reversed echo returns for more repeats |
| Mix | Original signal against the backwards echo |
| Output | Final level trim |
| Bypass | Passes the original audio, settings retained |

Every control is host-automatable and saved with the project. The window is
resizable and keeps its 3:2 aspect ratio. There is a live reversed-output trace
and an output meter. Processing adds no reported latency.

## Build

### Windows

Use PowerShell 7, CMake 3.22+, and either the sibling `sightline` MinGW
toolchain (auto-detected) or Visual Studio 2022 with Desktop development with
C++ and a CMake on `PATH`.

```powershell
./build.ps1                    # VST3 + standalone
./build.ps1 -Target tests      # headless DSP checks
./build.ps1 -Target smoke      # processor/editor checks and screenshot
./build.ps1 -Target package    # installer, VST3 ZIP and checksums in dist
./build.ps1 -Toolchain MSVC
```

The package target builds the VST3 and standalone, stages them with the quick
start in `dist`, zips the VST3 bundle, builds the Inno Setup installer, and
writes `dist/SHA256SUMS.txt`. Inno Setup 6 is auto-detected from the project or
sibling tools and the standard install locations; pass `-IsccPath` to use
another `ISCC.exe`.

The script finds JUCE 8.0.6 at `.tools/JUCE-8.0.6`, then the sibling
`sightline` copy. Pass `-JuceDir` to use another tree, or clone it yourself:

```powershell
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git .tools/JUCE-8.0.6
```

Builds go to `build/windows-mingw` or `build/windows-msvc`; the plugin bundle
and standalone are under `Verline_artefacts/Release/`.

### macOS

Download `verline-macOS.zip` for macOS 11 or later on Apple Silicon or Intel.
It contains the VST3, Audio Unit, and standalone app. The bundles are ad-hoc
signed. [Latest release](https://github.com/invot/verline/releases/latest)

- For Logic Pro and GarageBand, copy the complete `verline.component` to
  `~/Library/Audio/Plug-Ins/Components/`, then reopen the host. To validate the
  installed Audio Unit in Terminal, run `auval -v aufx Vrln Cdbx`.
- For VST3 hosts, copy `verline.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and rescan.
- To run the standalone app, open `verline.app` or copy it to `/Applications`.

The individual `verline-vst3-macos.zip`, `verline-au-macos.zip`, and
`verline-standalone-macos.zip` downloads are also available.

To build locally, install the Xcode Command Line Tools (`xcode-select --install`),
CMake 3.22 or later, and JUCE 8.0.6. Set `VERLINE_JUCE_DIR` to an existing JUCE
checkout or use `.tools/JUCE-8.0.6`.

```sh
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git .tools/JUCE-8.0.6
```

```sh
bash build-macos.sh build       # build and package all three formats
bash build-macos.sh tests       # run the headless checks; JUCE is optional
bash build-macos.sh smoke       # run the editor checks and render screenshots
bash build-macos.sh clean build # remove the macOS build tree before building
```

The bundles are under `build/macos/Verline_artefacts/Release/` in `VST3/`, `AU/`,
and `Standalone/`. The script copies the Audio Unit to `dist/verline.component`
and writes `dist/verline-macOS.zip`. Set `VERLINE_MACOS_ARCHITECTURES=arm64` or
`x86_64` for a single-architecture build. Set `JOBS` or pass a job count as the
second argument to control build parallelism. `MACOSX_DEPLOYMENT_TARGET` defaults
to `11.0`.

## Implementation

The engine keeps one stereo history buffer and one read head. The head's delay
grows at twice real time, so its read position moves backwards one sample per
sample: it replays the previous window at normal speed, reversed. Windows are
whole samples long, so each wet window is an exact sample-for-sample reverse of
the captured chunk, and channels are reversed independently. Short raised-cosine
edges hide the wrap between windows. A new Time setting takes effect at the
next window start, so moving it never clicks. Feedback writes the reversed
signal back into the history, so each repeat is a reversed copy of the previous
one and repeats darken through a fixed 4.8 kHz damping filter.

The audio callback uses fixed-size state, cached atomic parameter pointers, and
an allocation-free DSP engine. Parameters ramp over 20 ms. The active output has
a -0.2 dBFS sample-peak ceiling; it is not a true-peak limiter. Host bypass is
unchanged audio. Mono and stereo layouts are supported.

The standalone uses JUCE's audio-device settings and input-mute protection. No
sample sequencer, retrigger, or time stretching is used.

`VerlineTests` checks the transparent dry path, reverse direction, exact
sample-for-sample reversal against a plain `std::reverse` reference, independent
stereo reversal, feedback repeats, block-size independence, silence, stereo
coherence, non-finite input containment, time automation, click-free Time
changes, and extreme settings
from 22.05 to 192 kHz.
`VerlineSmoke` checks state recall, all presets in mono and stereo, host bypass,
editor creation, value formatting, preset buttons, and screenshots. `VerlineVST3Check` loads the
built bundle through the VST3 ABI and processes audio.

JUCE is an external dependency; review its AGPL/commercial license for
distribution. This is an original effect and includes no third-party code or
assets beyond JUCE.
