# Voice Changer AI

An open-source, real-time voice changer that makes your natural voice sound better for live streaming and YouTube VODs.

> Status: **planning**. No code yet. The tech stack is still being decided; see [HANDOFF.md](HANDOFF.md).

## Goal

Take a mic signal, shape it into a voice that is more pleasing on stream, and send it on to OBS, Discord, or a DAW with low enough latency to talk naturally.

- **Sliders** for the everyday controls: pitch, formant/tone, warmth, presence, de-ess, noise gate, compression, and output level.
- **Mod effects** for fun and character: reverb, echo, chorus, robot, radio, and similar presets.
- **Presets** that can be saved, shared, and switched live.
- **Mac and Windows** support from day one.
- **Standalone app**, and possibly a **VST3 / AU plugin** for use inside OBS, a DAW, or other hosts.
- **Light AI load.** Classic DSP does most of the work. Any AI feature (for example noise suppression or voice conversion) is optional and must stay small enough to run alongside a game.
- **Open source** under the MIT license.

## Non-goals (for now)

- Cloud processing. Everything runs locally.
- Heavy GPU voice cloning models that compete with the game for resources.

## License

MIT. See [LICENSE](LICENSE).
