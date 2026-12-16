# Changelog

## 1.3.0 — pattern library (stage 4)

- **Factory pattern library: 367 original patterns** across all 22 genres, written by the engine from curated per-genre recipes (no third-party MIDI): each genre's signature grooves as verse/chorus/pre-chorus/bridge parts, easy (Intermediate) and fast versions, its favourite blast types and double-bass kick patterns, breakdowns (also with choked stabs), intros, fills, odd-meter versions (7/8, 5/4, 6/8) for progressive, djent, technical death and modern metal, shuffles, open-hat and foot-splash variations.
- **Preset & Pattern Browser** (page 9): search words (name, genre, section, groove, technique, tags, tempo, meter), filters for genre, section, groove, difficulty, meter, tempo range and source (factory / mine), favorites (star in the list), a drawing of the chosen pattern's notes, and: insert after the selected section, replace the selected section, insert-loop-and-play, export as a MIDI file.
- **Your own patterns:** save the selected section as a pattern with a name and tags; they are stored in `Patterns/user-patterns.json` in the app-data folder, searchable alongside the factory ones, and can be deleted. Favorites are remembered.
- Inserted patterns keep their notes, tempo and meter (as section overrides) and are locked so *Regenerate All* keeps them; the section before is rewritten so its fill leads in. Undo removes the pattern again.
- Generation presets moved to the second tab of the same page.
- **Swing** in the MIDI editor: 50 % (straight) to 75 % (dotted), 67 % = triplet feel, on the selected notes or the whole section, at the editor grid.
- **Follow an external MIDI clock** (MIDI Routing page): Start, Stop, Continue, Song Position Pointer and 24 clocks per quarter note on the MIDI input drive playback, with the tempo measured from the clock; clock messages are not passed through. For the standalone app slaved to a hardware sequencer, drum machine or another DAW.
- **Preview-kit samples are handed to the audio thread lock-free** (hazard pointer, freed on the message thread), like the playback data: no locks remain on the audio thread.
- Command line: `notecomm patterns [words] [--genre --section --groove --meter --min-bpm --max-bpm]` and `notecomm pattern ID -o file.mid`.
- Tests: library size and coverage (every genre >= 10 patterns, 13+ grooves, 4 skills, 4+ meters, 6+ blasts, 6+ kick patterns, 8+ fill styles), every factory pattern renders a valid playable part deterministically, user patterns round-trip with their notes, every search filter, inserting and replacing; plug-in tests for inserting and playing a pattern, undo, saving a user pattern to disk, favorites and deleting.

## 1.2.0 — six more genres (stage 3)

- **Sludge Metal** (55-110 BPM): half-time and swung shuffles, doom washes, breakdowns, heavy floor-tom fills, long outros; snare far behind the beat.
- **Nu Metal** (85-130 BPM): the new **Bounce** groove (16th hats with an open hat every other bar, syncopated hip-hop kick figures, fat ghosted backbeat), half-time choruses, breakdowns; no blasts.
- **Symphonic Metal** (100-200 BPM): driving double bass and gallops, tom builds, cymbal stabs and long-form songs with interludes.
- **Speed Metal** (180-270 BPM): skank and double-time drive, 16th kicks, short snare fills, pushed cymbals.
- **Traditional Metal** (100-190 BPM): straight 8ths and gallops, the new **Shuffle** groove, single-kick feel, open hats, tom fills; no blasts or breakdowns.
- **Modern Metal** (110-200 BPM): half-time, djent syncopation, polyrhythmic cymbals, double-bass bursts, breakdowns, machine-flat kicks.
- **Shuffle groove** (any genre): triplet-feel hi-hat or ride, kicks on the strong beats with swung pickups, backbeat (half-time snare on 3 below 100 BPM), ghost notes on the swung partial.
- **Bounce groove** (any genre).
- Genre Selection page: five columns for the 22 genres.
- Tests: each new genre's vocabulary over full songs; every new genre differs from all other genres; the shuffle and bounce grooves; 264 full songs across all genres in the integration suite.

## 1.1.0 — per-drum hit control (stage 2)

- **Hit generator** (Drum Control Center): pick any drum or cymbal, how many hits (1-64), spacing (1/4 to 1/32 triplet), start bar/beat/16th, velocity, accents every N, crescendo or decrescendo, and feet/hands (alternate from either side, right only, left only). The hits go into the selected section and play from the next time the playhead reaches them, without stopping.
- **New kick patterns:** *Triple-Kick Bursts* (lead-other-lead 16th triplets on every pulse; a gallop where the tempo is too fast for the lead foot) and *Single Kick* (riff-locked, one foot, never faster than one foot can play).
- **Independent feet per section:** Alternating (R L R L), Lead Foot on Beats, Doubles (R R L L, alternating wherever a pair is too fast) or Single Foot (thinned to what one foot can play; accents win).
- **Hi-hat opening patterns:** always closed, open on every "and", at the bar end, every 2 bars, or on 2& and 4&.
- **Hi-hat foot:** pedal on the beats or on the "and", foot splashes on 2 and 4 or on the "and"; the left foot skips beats where it is on the kick pedal or a hand is on the hats.
- **Choked cymbal stabs:** accented crash stabs followed by a rest are grabbed an 8th later (choke notes of the drum map).
- **Rhythmic density** control (generation, automatable): how many notes the riff-locked kicks and ghost notes use.
- Drum Control Center columns now hold the selected section's settings for that drum (kick pattern, feet, fill style, hi-hat opening, foot and subdivision, transition fill, time-keeping cymbal, chokes, entry crash); changing one rewrites the section at once.
- The section inspector scrolls in short windows.
- Command line: `--feet`, `--hat-open`, `--hat-foot`, `--chokes`, `--density`; `list feet|hat-open|hat-foot`.
- Tests: hit runs (three kicks, feet, accents, crescendo, replace, clipping), triple and single kicks, every foot pattern, hi-hat opening and foot patterns, chokes, density, saving; plug-in test of a kick run with crescendo and a choked stab reaching the MIDI output.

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
