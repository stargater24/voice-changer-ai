# Handoff

Running notes so anyone (human or Claude) can pick up the project where it was left.

## Current state (2026-12-19)

- Repo: `stargater24/voice-changer-ai`, public, GPLv3.
- Local clone: `~/Developer/voice-changer-ai` on David's Mac.
- Docs only so far. Stack decided, no code yet.

## Decisions (2026-12-19)

| Topic | Decision |
|---|---|
| Sound goal | Polish (natural voice cleanup) first, character presets second |
| Use | Live, so low latency matters |
| Form | Standalone app and VST3/AU plugin from one codebase |
| Framework | JUCE (C++), free GPLv3 license, so the project is GPLv3 |
| Processing | Classic DSP chain first: gate, EQ, de-ess, compressor, pitch, formant, reverb |
| AI | Later. Design an opt-in voice-conversion module slot now, don't build it yet |
| Routing | Free virtual mic drivers: BlackHole (Mac), VB-Cable (Windows) |
| Hardware | Windows RTX 5080; Mac Apple Silicon ~48 GB shared with games |
| Roles | David directs and tests; Claude writes the code |
| Budget | Free tools only for now |

## AI budget (decided 2026-12-19)

- Windows (RTX 5080): an RVC-class real-time voice-conversion model fits alongside a game, at about 1 to 2 GB VRAM and roughly 5 to 10% GPU.
- Mac (Apple Silicon): a light model on the Neural Engine is workable but costs some game frames, so AI stays optional there.

## Open questions

- None right now.

## Next steps

1. Set up the JUCE project (CMake) that builds standalone + VST3 + AU.
2. Minimal pass-through prototype: mic in, one gain slider, audio out. Measure latency on Mac and Windows.
3. Add the DSP chain one block at a time, each with a slider.
4. Build the first "polish" preset.

## Log

- 2026-12-19: Repo and local folder created; README and this file added.
- 2026-12-19: Path decisions recorded; license switched from MIT to GPLv3 for JUCE.
