# Handoff

Running notes so anyone (human or Claude) can pick up the project where it was left.

## Current state (2026-12-19)

- Repo: `stargater24/voice-changer-ai`, public, GPLv3.
- Local clone: `~/Developer/voice-changer-ai` on David's Mac.
- v0.1 built on branch `feat/live-voice-chain`: JUCE 9.0.7 project (Standalone + VST3 + AU), live DSP chain with 14 knobs and 7 presets.
- Builds clean on David's Mac (M5 Pro, Command Line Tools only, CMake/Ninja from `pip3 --user`).
- 35 headless checks pass (`ctest --test-dir build`): pitch accuracy, formant movement, no-chipmunk pitch shifts, latency, every preset through the whole chain.
- Not yet tested by ear with a real mic, and not yet built on Windows.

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

## Code map

- `Source/PluginProcessor.*`: the chain (gate, EQ, compressor, pitch/formant, reverb). The AI slot is marked in `processBlock`.
- `Source/PitchFormantShifter.*`: phase-vocoder pitch shift with spectral-envelope formant control (~16 ms latency at 48 kHz).
- `Source/Parameters.h`: every knob's ID, range and default.
- `Source/Presets.h`: built-in presets.
- `Source/PluginEditor.*`: the knob window and preset menu.
- `Tests/DspTests.cpp`: headless checks. `Tools/EditorSnapshot.cpp`: renders the window to a PNG.

## Next steps

1. David tests by ear: standalone app + BlackHole into OBS. Tune presets from his feedback.
2. Build and test on Windows (RTX 5080 machine) with VB-Cable.
3. Add de-ess, input/output level meters, and save/load of user presets.
4. Later: the optional AI voice-conversion module in the marked slot.

## Log

- 2026-12-19: Repo and local folder created; README and this file added.
- 2026-12-19: Path decisions recorded; license switched from MIT to GPLv3 for JUCE.
- 2026-12-19: v0.1 live voice chain, presets, tests and snapshot tool added.
