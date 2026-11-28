# SJAM Repeater

A triple delay plugin (VST3, plus AU on macOS) by SJAM Audio, built with JUCE 8.

## Signal flow

```
Input ─┬──────────────────────────────────────────────────────────────┐ (dry)
       │                                                              │
       └─► Pre Drive ─► Delay 1 / 2 / 3 ─► Filters* ─► Dynamic Delay ─┴─► Mix ─► Output
                         (serial or parallel,       (ducker on the wet)
                          modulation on each tap)
* Filters sit either inside each tap's feedback loop or on the summed wet output.
```

## Sections

| Section | Controls |
|---|---|
| **Pre Drive** | On, Drive (0 to 36 dB), Tone (500 Hz to 20 kHz), Output, Type (Soft / Tube / Hard). 2x oversampled, wet path only, so the dry signal stays clean. |
| **Delay 1 / 2 / 3** | On, Time (1 ms to 4 s) or Sync + Division (1/32 to 1/1, with dotted and triplet values), Feedback (0 to 110 %), Level, Pan, Ping-Pong. Changing the time glides like tape. |
| **Routing** | **Parallel**: every tap is fed from the input. **Serial**: Delay 1 feeds Delay 2, which feeds Delay 3; each tap's level sets how much of it you hear. A tap that is switched off passes the chain straight through. |
| **Modulation** | On, Rate, Depth (0 to 10 ms of delay-time modulation), Stereo spread, Shape (Sine / Triangle / Random). Each tap runs at its own phase offset. Low depth gives chorus; slow random gives tape wow. |
| **Filters** | High-pass (Off to 2 kHz), Low-pass (1 kHz to Off), Resonance, Position (Feedback / Output). In *Feedback*, each repeat gets darker and thinner than the last one. |
| **Dynamic Delay** | Ducker with compressor controls: Threshold, Ratio, Knee, Attack, Hold, Release, Makeup, and Detect (Input / external Sidechain), plus a gain-reduction meter. While the source plays the repeats duck, then swell up in the gaps. Hold keeps them down between closely spaced phrases. |
| **Master** | Routing, Mix (dry stays at unity up to 50 %, wet reaches unity at 50 %), Output. |

Feedback above 100 % runs into a soft limiter inside the loop. The repeats bloom and sustain rather than running away.

## Building

You need CMake 3.22+ and a C++17 compiler (Xcode on macOS, Visual Studio 2022 on Windows). JUCE 8.0.4 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The built plugin is copied to your system plugin folder (`~/Library/Audio/Plug-Ins/VST3` and `Components` on macOS). macOS builds are universal (Apple Silicon + Intel).

To use an existing JUCE checkout instead of downloading it: `-DSJAM_JUCE_PATH=/path/to/JUCE`.

### Tests

```bash
cmake -B build -DSJAM_BUILD_TESTS=ON
cmake --build build --target SJAMRepeaterTests
./build/SJAMRepeaterTests_artefacts/Release/SJAMRepeaterTests [editor.png]
```

These offline checks cover echo timing and feedback decay, serial and parallel routing, tempo sync, the ducking depth and its recovery, stability under extreme settings, and the mono-to-stereo layout.

### CI

`.github/workflows/build.yml` builds the macOS (VST3 + AU) and Windows (VST3) plugins on every push. Download them from the run's **Artifacts**.

## Layout

```
Source/
  Parameters.h/.cpp      parameter IDs and ranges
  PluginProcessor.*      routing, mixing, control-rate updates
  PluginEditor.*         UI
  DSP/DelayLine.h        stereo feedback delay (Hermite interpolation, in-loop filters, ping-pong)
  DSP/Overdrive.h        oversampled waveshaper
  DSP/Ducker.h           compressor-style ducker
  DSP/Lfo.h              modulation LFO
  DSP/Filters.h          TPT state-variable filters, DC blocker, smoothers
Tests/TestMain.cpp       offline test runner
```
