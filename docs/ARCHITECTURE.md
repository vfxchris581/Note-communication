# Architecture

```
engine/            Shared C++17 generation engine (no JUCE, no dependencies)
  include/notecomm/
    Types.h        articulations, kit pieces, limbs, hits, skill limits, kit config
    Params.h       genres, sections, groove/blast/kick/fill styles, controls, settings
    Genre.h        per-genre knowledge (tempo, vocabulary weights, feel, song form)
    Meter.h        pulses/backbeats/half-time for any meter (7/8 = 2+2+3, 6/8, 12/8, …)
    Song.h         song model + Generator API (arrange, generate, variations, flatten)
    Performance.h  physical drummer model (enforce + analyze)
    Humanizer.h    velocity and micro-timing
    Params.h       also: humanization profiles and controls (src/HumanizeProfiles.cpp)
    DrumMap.h      editable library mappings + fallbacks
    Midi.h         SMF type 0/1 writer and strict reader
    Project.h      .mdm projects, .mdmpreset presets, .mdmap maps (JSON)
    Editing.h      note-editing operations used by the MIDI editor
    Analysis.h     statistics, playability check, text tabs
  src/             Groove.cpp, DoubleBass.cpp, Blast.cpp, Fill.cpp, Generator.cpp, ...
cli/               notecomm command-line tool
app/               JUCE plugin project: VST3 + Standalone from the same AudioProcessor
tests/             unit + integration tests (engine)
app/tests/         headless plugin tests (real processor and editor)
```

## Genres and grooves

22 genre profiles (`engine/src/Genre.cpp`) each give a tempo range, a weighted vocabulary of grooves, blasts, kick patterns, fills and time-keeping cymbals, a feel (snare lay-back, cymbal push, kick consistency, ghost tendency, tom preference) and a song form. Section types re-weight the vocabulary (breakdowns favour breakdown grooves, choruses double bass and crashes, intros toms and half-time...) and the performance controls steer it further.

Grooves: straight beat, half-time, double-time, thrash skank, d-beat, double bass, gallop, blast (10 blast types), breakdown, djent syncopation, polyrhythm, doom, tom groove, **shuffle** (triplet feel: cymbal on the 1st and 3rd triplet partial, swung kick pickups, half-time snare below 100 BPM) and **bounce** (nu-metal: 16th hats, syncopated hip-hop kick figures, ghosted backbeat).

## Generation pipeline (per section)

1. **Resolve the section style** deterministically from the section seed: groove, blast type, kick pattern, cymbal voice and rate, backbeat articulation, crash pairing, ghost density, and a **riff motif** (a 16th-note rhythm that breakdown, djent, syncopated and groove kicks lock to). Neighbouring sections can be resolved the same way, so a transition can, for example, build into a blast.
2. **Render bars.** Each bar gets a phrase role (main / varied / 4-bar / 8-bar). A fill plan sizes fills by phrase position and by the next section, then the groove renderer writes the bar up to the fill and the fill renderer writes the rest. Crashes land on section entries, after fills, and on 8-bar phrases in busy parts.
3. **Foot/hat decision.** If closed hats and left-foot kicks meet, the section either moves those kicks to the right foot (when one foot can manage them) or rides the ride for the whole part, the way a drummer would. Hats never flip back and forth note by note.
4. **Physical enforcement.** Duplicates are merged, at most one stroke per limb at a time, two hands and two feet. Per-limb stroke rates come from the skill level, doubles are limited (no triple strokes above single speed), gravity rolls have their own limit, and moving between distant drums takes time. Hat pedal vs second kick pedal is handled. Strokes are re-stuck to the other limb when it is free, otherwise the lower-priority note is dropped. User-edited notes are never removed.
5. **Humanization** (see below).

Every random choice uses a platform-independent xoshiro256** generator (no `std::` distributions), so a seed reproduces the same part on every OS and compiler.

## Humanization model

Six profiles (Tight Studio, Technical Metal, Aggressive Metal, Natural Live, Machine-Tight, Loose Human) set thirteen controls at once; the amount (0-100 %) scales all of them, so 0 % is the exact programmed part. Every effect is tied to the music, never plain noise:

- **Velocity**: intensity and performance attack; accent strength (accented strokes and backbeats against the strokes between them); hi-hat/ride articulation (shoulder on the beat, tip on subdivisions); cymbal accents; ghost-note level (always 18-58); roll crescendo across each fill phrase towards the landing; kick consistency (bends the genre's flatness either way) and snare consistency; weaker left hand off accents; lead-foot balance; slow correlated dynamic drift per limb; fatigue in long double-bass runs, shaped by skill.
- **Timing**: groove feel per instrument (snare lay-back, cymbal push) scaled by the groove-feel control; a shared tempo drift (one internal clock for the whole drummer) plus per-limb drift and jitter, which tighten in fast streams. Tightness 1 = exact grid. Strokes on one limb keep their order and at least half their written spacing. Flam spacing follows the flam-width control (8-34 ms).

Changing any humanization control re-performs the existing notes (`AppState::rehumanizeLive`); the new playback data is swapped in at once, so the next MIDI note the playhead reaches already uses it.

## Plugin / standalone

`NoteCommProcessor` (app/src/PluginProcessor.*) is the only processor class; JUCE wraps it as a VST3 and as a standalone app. The editor and the audio thread talk through:
- `AppState`: the song, map, undo history, mute/solo (message thread).
- `PlaybackData`: an immutable, pre-mapped event list swapped with `std::atomic_store`, so the audio thread never locks or allocates.
- Playback follows the host's PPQ position (tempo changes and loops come for free) or an internal transport with a fractional-tick clock (sample-accurate, no drift).
- State: JSON (project + map + options + parameter tree) in `getStateInformation`.

## Per-drum controls (engine/src/Footwork.cpp, Editing.cpp)

After a section's groove and fills are written, four post-passes apply the section's per-drum settings, before the physical model:

- **Foot pattern** reassigns the generated kicks to the feet (alternating, lead on beats, doubles where a pair is playable, single foot thinned to one foot's speed with accents winning). If the left foot then plays kicks and the kit has no clutch, closed hats move to the ride.
- **Hi-hat opening** opens hand-played hats at the chosen positions (fills and user notes untouched).
- **Hi-hat foot** replaces the generator's pedal notes with the chosen pulse or foot splashes, skipping positions where the left foot is on the kick or (for splashes) a hand is on the hats.
- **Chokes** add a choke note an 8th after accented crash stabs that the same hand follows with a rest.

`edit::addRun` writes a run of user notes on one drum (count, spacing, start, velocity, accents, crescendo, feet/hands). User notes are never moved or removed by the physical model.

## Pattern library (engine/src/PatternLibrary.cpp)

The factory library is built once from recipes derived from each genre profile (its top grooves, blast types, kick patterns and fill styles, plus easy/fast, breakdown, intro, odd-meter, shuffle and hi-hat-technique variations). A pattern stores its recipe (section type, bars, section parameters, controls, seed), not notes, so it renders identically everywhere and the library costs no data files. Ids are stable (genre-section-technique-tempo-meter-skill) because favorites refer to them. User patterns store their notes and live in `user-patterns.json` in the app-data folder. `insertPattern` places a pattern as a locked section with its own tempo and meter.

## User interface (app/src)

The editor (`PluginEditor.*`) is a top bar (project, undo, transport, MIDI out with an activity light), a sidebar with the eleven numbered pages (`Pages.*`) and a status line. Pages are created on first use and keep their state.

| Page | Components |
|---|---|
| 1 Main Beat Generator | `ControlPanel` (song, generation, fills), `Timeline`, `DrumGrid` |
| 2 Genre Selection | genre cards drawn from `GenreProfile` |
| 3 Drum Control Center | one column per drum group (amounts, test, mute, solo, MIDI note), `ControlPanel` (kit) |
| 4 Humanization | `HumanizePage` (profiles, amount, 13 controls, performance preview) |
| 5 MIDI Editor | `Timeline`, `DrumGrid`, `SectionInspector` |
| 6 MIDI Routing | output, channel, map, DAW sync, `MidiMonitor` |
| 7 Song Arranger | `Timeline`, section table, `SectionInspector` |
| 8 MIDI Mapping | `MappingEditor` |
| 9 Preset & Pattern Browser | `PatternBrowser` (filters, results, preview, insert/replace/loop/export, user patterns) and `PresetBrowser` tabs |
| 10 MIDI Export | `ExportBar` and explanation |
| 11 Settings | preview kit, `KitEditor`, `MixerView` |

`MidiMonitorFeed` is a lock-free single-producer/single-consumer ring: the audio thread records every note-on it sends; the monitor drains it on the message thread. A full ring drops monitor entries only, never MIDI.
