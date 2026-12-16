# Changelog

## 1.0.0 — first Note Communication build (stage 1)

Note Communication starts from the generation engine and plug-in of Metalidim 0.6 and is developed as a dedicated metal MIDI drum generator (VST3 + standalone). The Metalidim DAW is not part of it.

- **Interface organized into eleven numbered pages:** Main Beat Generator, Genre Selection, Drum Control Center, Humanization, MIDI Editor, MIDI Routing, Song Arranger, MIDI Mapping, Preset Browser, MIDI Export, Settings. Each page states what it is for; a status line shows the MIDI output, channel, map, genre and humanization.
- **Humanization profiles:** Tight Studio Drummer, Technical Metal Drummer, Aggressive Metal Drummer, Natural Live Drummer, Machine-Tight Metal, Loose Human Performance.
- **Humanization amount 0-100 %** (0 % = exactly as programmed) and 13 independent controls: tightness, timing drift, groove feel, velocity variation, accent strength, ghost notes, intensity, kick consistency, snare consistency, hi-hat articulation, cymbal accents, flam width, roll crescendo. All are automatable; the profile is an automatable choice.
- **Live humanization:** any change re-performs the existing notes and the next note the playhead reaches uses it, without stopping playback.
- **Performance preview** on the Humanization page: velocity and timing of the first two bars of the selected section.
- **Drum Control Center:** a column per drum group with its generation amounts, a test button per sound, mute, solo and the MIDI note it sends; kit configuration.
- **MIDI Routing page:** MIDI output, channel 1-16 (saved with the DAW project), drum map, DAW transport/tempo sync, loop, routing notes per DAW, and a **MIDI output monitor** with per-drum activity lights and a list of every note sent.
- **Song Arranger page:** arrangement strip, section table and section inspector.
- **Preset Browser** with search.
- **Real-time safety:** the audio thread no longer allocates a MIDI buffer per block, and playback data is handed over with a hazard pointer so it is never freed on the audio thread. Notes sounding when the MIDI channel changes are ended on their own channel.
- Tests: humanization profiles and every control; the three-kick example (three hits → three note-ons); velocity edited during playback; MIDI channel change and restore; host automation of the profile; every page renders.
- CI for this repository: tests on macOS, Windows and Linux; pluginval; macOS DMG; Windows installer; releases.
