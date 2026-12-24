# Pswn Comp

A VST3 compressor (plus AU on macOS) with a live level and gain-reduction display.
Its workflow is inspired by modern visual compressors such as FabFilter Pro-C 2.
It is an independent project with its own code and design, not affiliated with FabFilter.

## Features

- Scrolling input, output and gain-reduction history; drag it to set the threshold
- Transfer curve with a live level dot, and input / gain-reduction / output meters
- Eight styles: Clean, Classic, Opto, Vocal, Mastering, Bus, Punch, Pumping
- Threshold, ratio (up to inf:1), knee, range, attack, release, auto release, hold
- Lookahead up to 20 ms with latency reported to the host
- External sidechain, sidechain high/low-pass, sidechain listen
- Stereo link, mid-only and side-only modes
- Input, makeup, auto gain, dry/wet mix, output
- 2x / 4x oversampling and host-aware bypass

The styles are original algorithms (different detector and release behaviour),
not emulations of particular hardware or of another plugin.

## Getting a build

**From GitHub:** open the **Actions** tab, pick the latest successful *Build* run and
download the artifact for your system.

Copy `Pswn Comp.vst3` to:

| System  | Folder |
|---------|--------|
| Windows | `C:\Program Files\Common Files\VST3` |
| macOS   | `~/Library/Audio/Plug-Ins/VST3` |
| Linux   | `~/.vst3` |

macOS builds are not notarised. If the DAW refuses to load one, run
`xattr -cr "~/Library/Audio/Plug-Ins/VST3/Pswn Comp.vst3"` with `~` written out as your home folder.

**From source** (CMake 3.22+ and a C++17 compiler; JUCE is downloaded automatically):

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```

## Layout

- `Source/CompressorEngine.h` – compressor DSP, no framework dependency
- `Source/PluginProcessor.*` – parameters, oversampling, sidechain, state
- `Source/PluginEditor.*` – interface
- `tests/` – DSP tests and a VST3 load test

## Licence

Built with [JUCE](https://juce.com), which is dual licensed (AGPLv3 or commercial).
To distribute this plugin without releasing its source you need a JUCE licence that permits it.
