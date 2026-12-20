# Voice Changer AI

An open-source, real-time voice changer that makes your natural voice sound better for live streaming and YouTube VODs.

> Status: **planning**. Stack chosen, no code yet. See [HANDOFF.md](HANDOFF.md).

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

## Signal chain (v1)

```
Mic → Noise gate → EQ → De-ess → Compressor → Pitch → Formant → Reverb → Output
                                         ↑
                    (future: optional AI voice-conversion slot)
```

## Target hardware

- Windows: NVIDIA RTX 5080.
- Mac: Apple Silicon, ~48 GB unified memory shared with the game.

The DSP chain should use a small fraction of one CPU core. Any AI module must leave the game plenty of GPU and memory headroom.

## License

GPLv3, required by JUCE's free license. See [LICENSE](LICENSE).
