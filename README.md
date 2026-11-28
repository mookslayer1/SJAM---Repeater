# Grim Repeater v2.0

SJAM Audio's triple delay plugin, built with JUCE 8. It comes as a VST3, plus an AU on macOS.

## Signal flow

```
Input ─┬─────────────────────────────────────────────────────────────┐ (dry)
       │                                                             │
       ├─► Delay 1 ─┐                                                │
       ├─► Delay 2 ─┼─► Dynamic Delay (ducker on the wet) ───────────┴─► Mix ─► Output
       └─► Delay 3 ─┘
            (parallel shown; in serial, Delay 1 → Delay 2 → Delay 3)

Inside each delay:
  in ─► [Drive: Pre] ─► delay line (Mod on the time, Filter in the feedback loop) ─► [Drive: Post] ─► [Filter: Out] ─► level / pan
```

## Delay modules

Each delay is a self-contained unit with its own Drive, Mod and Filter.

| Control | What it does |
|---|---|
| **Off / On / Link** | **Off** bypasses the delay. **On** runs it, and Drive and Mod use their own switches. **Link** turns Drive and Mod on and off together with the delay. |
| Time / Sync + Division | 1 ms to 4 s, or tempo sync from 1/32 to 1/1 (dotted and triplet values too). Changing the time glides like tape. |
| Feedback | 0 to 110 %. Above 100 % the repeats bloom through a soft limiter instead of running away. |
| Level, Pan, Ping-Pong | Output level, stereo position, and repeats that bounce left and right. |
| **Drive** (Pre / Post) | **Pre** drives the signal going into the delay. **Post** drives every repeat that comes out. The stage has low headroom, so at low settings peaks round off smoothly. Turned all the way up, it becomes a squishy, sagging fuzz. Controls: Drive, Tone, Output. |
| **Mod** | Modulates the delay time: Rate, Depth (0 to 10 ms), Stereo spread, and Shape (Sine / Triangle / Random). Settings range from chorus to tape wow. |
| **Filter** (Fdbk / Out) | High-pass, Low-pass and Resonance. In **Fdbk** each repeat gets darker and thinner than the last; in **Out** the filter shapes this delay's output once. |

## Global

- **Dynamic Delay:** a ducker on the wet signal with Threshold, Ratio, Knee, Attack, Hold, Release and Makeup. **Detect** chooses between the input and an external sidechain. While the source plays, the repeats duck, then swell back up in the gaps.
- **Master:**
  - **Routing:** in Serial, each delay feeds the next; in Parallel, all three take the input.
  - **Mix:** dry stays at unity up to 50 %, and wet reaches unity at 50 %.
  - **Output:** overall output level.

## Building

You need CMake 3.22+ and a C++17 compiler. JUCE 8.0.4 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

GitHub Actions (`.github/workflows/build.yml`) builds a universal macOS **Grim-Repeater-v2.0.dmg** containing `Install Grim Repeater v2.0.pkg`. Download it from each run's Artifacts.

### Tests

```bash
cmake -B build -DSJAM_BUILD_TESTS=ON
cmake --build build --target GrimRepeaterTests
./build/GrimRepeaterTests_artefacts/Release/GrimRepeaterTests [editor.png]
```

## Credits

The title font is [Pirata One](https://fonts.google.com/specimen/Pirata+One) by Rodrigo Fuenzalida and Nicolas Massi, used under the SIL Open Font License (`Resources/Fonts/PirataOne-OFL.txt`).
