# DEFORM – Bit Distortion Unit (DF-1)

A JUCE 8 effect plugin: distortion (soft / hard / fold / rectify + tube + mech), resonant low-pass filter,
one-knob compressor with Phat mode, bit/rate crusher, mix, level, auto-gain, delta, oversampling (2x/4x/8x),
output limiter with RMS/peak meter, A/B slots, undo/redo, presets and a randomiser.

Formats: **VST3** (Windows, macOS, Linux) and **Audio Unit `.component`** (macOS only).

## Easiest way to get the Windows and macOS files (no compiler needed)

1. Create a new GitHub repository and upload this whole folder (keep `.github/workflows/build.yml`).
2. Open the **Actions** tab. The "Build Deform" workflow runs by itself (about 10 minutes).
3. Open the finished run and download the artifacts:
   * `Deform-windows-VST3`  ->  `Deform.vst3`
   * `Deform-macos-VST3`    ->  `Deform.vst3`
   * `Deform-macos-AU-component` -> `Deform.component`
   * `Deform-linux-VST3`    ->  `Deform.vst3`

## Install

| System  | VST3 folder                                   | AU folder (`.component`)           |
|---------|-----------------------------------------------|------------------------------------|
| Windows | `C:\Program Files\Common Files\VST3`          | n/a                                |
| macOS   | `~/Library/Audio/Plug-Ins/VST3`               | `~/Library/Audio/Plug-Ins/Components` |
| Linux   | `~/.vst3`                                     | n/a                                |

Then rescan plugins in your DAW.

**macOS:** files downloaded from the internet are quarantined. If the DAW refuses to load the plugin, run:

    xattr -cr ~/Library/Audio/Plug-Ins/VST3/Deform.vst3
    xattr -cr ~/Library/Audio/Plug-Ins/Components/Deform.component

(The workflow signs ad-hoc, which is enough for personal testing. Distributing to others needs an Apple Developer ID.)
To check the AU: `auval -v aufx Dfm1 Dfrm`.

## Build locally

Requirements: CMake 3.22+, a C++17 compiler (Visual Studio 2022 / Xcode / GCC 9+), and on Linux the packages listed in the workflow.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel 2

Output: `build/Deform_artefacts/Release/VST3/Deform.vst3` (and `AU/Deform.component` on macOS).
Add `-DDEFORM_COPY_AFTER_BUILD=ON` to copy the plugin to your system plugin folder after building.
JUCE is downloaded automatically (needs internet on the first configure).

## Notes
* JUCE is licensed under AGPLv3 or a commercial license. Check which applies before you release the plugin.
* Oversampling applies to the distortion stage and reports its latency to the host; the dry path is delay-compensated.
* Keyboard: Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z (or Y) redo. Double-click a knob to reset it. The window is resizable.
