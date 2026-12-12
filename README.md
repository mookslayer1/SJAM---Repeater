# Grim Repeater v3.2

SJAM Audio's triple delay plugin, built with JUCE 8. It comes as a VST3, plus an AU on macOS.

## Signal flow

```
Input ─┬─────────────────────────────────────────────────────────────┐ (dry)
       │                                                             │
       ├─► Delay 1 ─┐                                                │
       ├─► Delay 2 ─┼─► Dynamic Delay (ducker on the wet) ───────────┴─► Mix ─► Output
       └─► Delay 3 ─┘
            (parallel shown; in serial, Delay 1 → Delay 2 → Delay 3)

Inside each delay, four modules run in an order you choose (default shown):
  in ─► Drive ─► Mod ─► Delay ─► Filter ─► level / pan

Any of Drive, Mod and Filter can be switched to LOOP: it leaves the chain and runs
inside the Delay's feedback path instead (loop order: Drive ─► Filter ─► Mod):
  in ─► ... ─► Delay ─┬─► out
               ▲      │
               └─ [Drive ─► Filter ─► Mod] ◄─┘ (× feedback)
```

## Delay modules

Each delay is a self-contained unit with its own Drive, Mod and Filter.

| Control | What it does |
|---|---|
| **Off / On / Link** | **Off** bypasses the delay. **On** runs it, and Drive and Mod use their own switches. **Link** turns Drive and Mod on and off together with the delay. |
| Time / Sync + Division | 1 ms to 4 s, or tempo sync from 1/32 to 1/1 (dotted and triplet values too). Changing the time glides like tape. |
| Feedback | 0 to 110 %. Above 100 % the repeats bloom through a soft limiter instead of running away. |
| Level, Pan, Ping-Pong | Output level, stereo position, and repeats that bounce left and right. |
| **Chain order** | Each module (Delay, Drive, Mod, Filter) has up/down arrows. They move it earlier or later in that delay's chain, and the modules stack in signal order. All 24 orders are available, and the order is saved with presets and automatable. |
| **LOOP** | On Drive, Mod and Filter. Puts the module inside that delay's feedback loop, so every repeat goes through it again. A looped Filter makes each repeat darker or thinner than the last. A looped Drive gets dirtier with every pass. A looped Mod smears the pitch further on each repeat. Looped modules sit indented under the Delay with a feedback arrow, and the Mod's 1 ms vibrato offset is taken off the delay time so the echoes stay on time. |
| **Drive** | Low headroom, so at low settings peaks round off smoothly; fully up, it's a squishy, sagging fuzz. Before the Delay it drives the input; after it, it drives every repeat. Controls: Drive, Tone, Output. |
| **Mod** | Rate, Depth (0 to 10 ms), Stereo spread and Shape (Sine / Triangle / Random). Directly next to the Delay it wobbles the delay time, from chorus to tape wow. Anywhere else it's a vibrato at that point in the chain. The well shows which: DELAY TIME or VIBRATO. |
| **Filter** | High-pass and Low-pass with fixed, gentle 12 dB/oct Butterworth slopes. |

## Global

- **Dynamic Delay:** a ducker on the wet signal with Threshold, Ratio, Knee, Attack, Hold, Release and Makeup. **Detect** chooses between the input and an external sidechain. While the source plays, the repeats duck, then swell back up in the gaps.
- **Master:**
  - **Routing:** in Serial, each delay feeds the next; in Parallel, all three take the input.
  - **Mix:** dry stays at unity up to 50 %, and wet reaches unity at 50 %.
  - **Output:** overall output level.

## Plugin name and versions

The plugin is always called **Grim Repeater** (files `Grim Repeater.vst3` / `.component`), so hosts like SuperRack and LUNA keep finding it in saved shows and sessions after an update. The version number is shown in the plugin window, and in the installer / DMG names.

## Building

You need CMake 3.22+ and a C++17 compiler. JUCE 8.0.4 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

GitHub Actions (`.github/workflows/build.yml`) builds on the developer's own Mac (a self-hosted runner registered to this repo). Each build on `main` installs itself into `~/Library/Audio/Plug-Ins` (VST3 + AU) and removes older Grim Repeater / SJAM Repeater copies. It also uploads **Grim-Repeater-v3.2.dmg** (containing `Install Grim Repeater v3.2.pkg`) as an artifact for sharing.

To set up the runner on a Mac, get a token from *Settings → Actions → Runners → New self-hosted runner* and run:

```bash
curl -fsSL https://raw.githubusercontent.com/mookslayer1/SJAM---Repeater/main/scripts/setup-mac-runner.sh | bash -s -- YOUR_TOKEN
```

### Tests

```bash
cmake -B build -DSJAM_BUILD_TESTS=ON
cmake --build build --target GrimRepeaterTests
./build/GrimRepeaterTests_artefacts/Release/GrimRepeaterTests [editor.png]
```

## Credits

The title font is [Pirata One](https://fonts.google.com/specimen/Pirata+One) by Rodrigo Fuenzalida and Nicolas Massi, used under the SIL Open Font License (`Resources/Fonts/PirataOne-OFL.txt`).
