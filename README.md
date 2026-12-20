# Voice Mode

Voice Mode is an open-source, real-time voice changer that makes your natural voice sound better for live streaming and YouTube VODs.

> Status: **first working version (v0.1)**. Live DSP chain with sliders and presets builds on Mac. See [HANDOFF.md](HANDOFF.md).

![Voice Mode window](docs/screenshot.png)

## Goal

Take a mic signal, shape it into a voice that is more pleasing on stream, and send it on to OBS, Discord, or a DAW with low enough latency to talk naturally while live.

- **Polish first:** presets that clean up and flatter a natural voice ("radio voice").
- **Characters second:** fun character presets built on the same chain.
- **Sliders** for the everyday controls: noise gate, EQ (warmth, presence), de-ess, compressor, pitch, formant, reverb, output level.
- **Mac and Windows** from day one.
- **Standalone app and VST3 / AU plugin** from one codebase.
- **Light AI load.** Classic DSP does the work. An optional AI voice-conversion module has a slot in the design from the start but is not built yet, and must stay opt-in.
- **Free tools only** for now, including free virtual mic drivers.

## Tech stack

- **[JUCE](https://juce.com/) (C++)**, using its free GPLv3 license. One codebase builds the standalone app, VST3 (Mac + Windows), and AU (Mac).
- **Audio routing:** free virtual mic drivers, [BlackHole](https://github.com/ExistentialAudio/BlackHole) on Mac and [VB-Cable](https://vb-audio.com/Cable/) on Windows, so OBS and Discord can pick up the processed voice.

## Signal chain (v0.1)

```
Mic → Input → Noise gate → Low cut → Warmth → Presence → Air → Compressor + Makeup
    → Pitch / Formant → Reverb → Output
                ↑
   (future: optional AI voice-conversion slot)
```

- The voice is taken from the **first input channel** (where a mic usually is) and sent to every output channel.
- **Pitch** moves the note while keeping your natural tone, so no chipmunk effect. **Formant** changes the size/character of the voice without changing the note.
- The pitch/formant stage adds about **16 ms** of delay (768 samples at 48 kHz). It is reported to hosts so OBS/DAWs can line things up.
- De-ess is planned but not in v0.1.

### Presets

| Polish | Character |
|---|---|
| Natural (all off) | Giant |
| Stream Ready | Tiny Critter |
| Deep Broadcast | Arena Announcer |
| Bright & Clear | |

## Build (Mac)

Needs the Xcode Command Line Tools, CMake and Ninja. (No Homebrew? `pip3 install --user cmake ninja` works.)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Outputs, under `build/VoiceChangerAI_artefacts/Release/`:

- `Standalone/Voice Mode.app`
- `VST3/Voice Mode.vst3` (copy to `~/Library/Audio/Plug-Ins/VST3`)
- `AU/Voice Mode.component` (copy to `~/Library/Audio/Plug-Ins/Components`)

Windows builds use the same commands from a Visual Studio developer prompt (not yet tested).

## Use it on stream (Mac)

1. Install [BlackHole 2ch](https://github.com/ExistentialAudio/BlackHole) (free).
2. Open the standalone app. On the bar at the top, pick your mic under **Mic** and **BlackHole 2ch** under **Send to**, then tick **Mic live**. Your choices are remembered next time.
3. In OBS or Discord, pick **BlackHole 2ch** as the microphone.
4. To hear yourself, monitor BlackHole in OBS (headphones only, to avoid feedback).

The mic and the output can be any pair, even at different sample rates (for example an AirPods mic at 24 kHz into 48 kHz speakers): the app converts the mic's rate to match. The bar also shows the total delay (device buffer + processing) so you can line up audio and video in OBS. In the plugin versions the bar is hidden, because the host picks the devices.

On Windows the same steps work with [VB-Cable](https://vb-audio.com/Cable/) ("CABLE Input" as the app output, "CABLE Output" as the mic in OBS/Discord).

## Target hardware

- Windows: NVIDIA RTX 5080.
- Mac: Apple Silicon, ~48 GB unified memory shared with the game.

The DSP chain should use a small fraction of one CPU core. Any AI module must leave the game plenty of GPU and memory headroom.

## License

GPLv3, required by JUCE's free license. See [LICENSE](LICENSE).
