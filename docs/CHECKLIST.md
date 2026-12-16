# Development checklist

Every requirement of the project specification, with its current state. Updated at the end of every development stage.

| Mark | Meaning |
|---|---|
| ✅ | Implemented and covered by automated tests |
| 🟡 | Partly implemented (what is missing is stated) |
| ⬜ | Not started |
| 👤 | Implemented, but needs checking by a person with the DAW, drum library or hardware. Not claimed as verified |

**Stage log**

| Stage | Contents | State |
|---|---|---|
| 1 | Engine and plug-in brought over from Metalidim 0.6 (DAW removed); humanization profiles and controls; the eleven-page interface; MIDI channel, MIDI monitor; lock-free playback hand-over and no allocation in the audio callback; CI for this repository | ✅ all tests pass on macOS, Windows and Linux in GitHub Actions; DMG and Windows installer built, installed and validated |
| 2 | Per-drum hit control: hit generator, triple and single kicks, independent feet, hi-hat opening and foot patterns, choked stabs, rhythmic density | ✅ |
| 3 | The six missing genres, with two new grooves (Shuffle, Bounce) | ✅ |
| 4 | Pattern library (367 original factory patterns) with search, filters, favorites, categories and user patterns | ✅ |
| 5 | Remaining gaps: swing in the editor, external MIDI clock, lock-free preview-kit hand-over | ✅ |
| Next | Needs you: trying it in your DAWs and drum libraries (👤 rows), signing certificates, publishing a release (push a `v1.3.0` tag) | 👤 |

## 1. Platforms and distribution

| Requirement | State | Notes |
|---|---|---|
| VST3 plug-in, macOS (Apple Silicon + Intel) | ✅ | Universal binary (arm64 + x86_64 checked with lipo); pluginval passes |
| VST3 plug-in, Windows 10/11 | ✅ | x64 build; pluginval passes (Windows Server runner, not yet run on a desktop Windows 10/11 by a person) |
| macOS DMG with correct install locations | ✅ | DMG has *Applications* and *VST3 Plug-Ins* links; CI mounts it, installs the VST3 and runs pluginval |
| Windows installer (EXE) | ✅ | Inno Setup; installs the VST3 to `Common Files\VST3`; CI installs silently, runs pluginval on the installed VST3 and uninstalls |
| Standalone application | ✅ | JUCE standalone of the same processor and editor |
| Code signing / notarization preparation | 🟡 | Workflows sign and notarize when the secrets in [SIGNING.md](SIGNING.md) exist; no certificate configured yet |
| Versioned GitHub releases with installers | 🟡 | `release.yml` on a `vX.Y.Z` tag; no release published yet |
| C++ / JUCE / CMake | ✅ | |

## 2. Genres

| Genre | State |
|---|---|
| Thrash, Death, Technical Death, Black, Progressive, Djent, Metalcore, Deathcore, Melodic Death, Groove, Heavy, Power, Doom, Industrial | ✅ each with its own groove, blast, kick and fill vocabulary, tempo range, feel and song form; style tests check genre signatures |
| Grindcore, Hardcore | ✅ (extra) |
| Sludge, Nu Metal, Symphonic, Speed, Traditional, Modern | ✅ Sludge and Traditional use the new triplet *Shuffle* groove, Nu Metal the hip-hop *Bounce*; tests check each genre's vocabulary and that every new genre differs from all 21 others |

## 3. Real-time MIDI output

| Requirement | State | Notes |
|---|---|---|
| Real-time MIDI generation and VST3 MIDI output | ✅ | Sample-accurate (< 1 ms) in plug-in tests |
| Generated hits reach the drum instrument (three-kick example) | ✅ | Test: three kick hits → exactly three note-ons |
| Velocity / dynamics changes reach the instrument during playback | ✅ | Test: velocity edited while playing is the one sent |
| Humanization changes during playback | ✅ | Host automation of the profile re-performs the notes at once (test) |
| Kick, snare, tom, hi-hat, cymbal, double-kick, blast, roll generation | ✅ | Integration and style tests |
| Individual hit generation per drum ("generate three kick hits") | ✅ | Hit generator; plug-in test: a 4-kick run with crescendo is sent as 4 note-ons 80 → 120 |
| Individual hit timing control | ✅ | MIDI editor, humanizer |
| Real-time pattern editing | ✅ | Edits rebuild the playback data; picked up on the next block |
| MIDI note mapping | ✅ | |
| MIDI channel selection | ✅ | 1-16, saved with the DAW project (test); notes sounding on the old channel are ended on it |
| MIDI output monitoring | ✅ | Monitor page and activity light; test checks every sent note is recorded |
| DAW tempo and transport sync | ✅ | Host PPQ, tempo changes, loop, locate (tests) |
| External MIDI clock input | ✅ | *Follow external MIDI clock* (MIDI Routing page): Start, Stop, Continue, Song Position Pointer, 24 ppq with measured tempo; plug-in test: kicks follow a 120 BPM clock within 4 ms. Not yet tried with real hardware 👤 |
| Note-on / note-off handling, no stuck notes | ✅ | All-notes-off on stop, locate, loop wrap, song end and channel change (tests) |
| Correct timestamps and buffer scheduling | ✅ | |
| Works in DAWs that route VST3 MIDI output | 👤 | See [DAW_GUIDE.md](DAW_GUIDE.md). Not yet checked by a person in any DAW |
| Superior Drummer 3, EZdrummer, SSD, GetGood, Kontakt, Addictive Drums | 👤 | Maps from published note layouts; not yet played through the real libraries |

## 4. Drum Control Center

| Requirement | State | Notes |
|---|---|---|
| Separate section per drum (kick, snare, hi-hat, toms, cymbals) | ✅ | Page 3: amounts, test per sound, mute, solo, MIDI note |
| Kick velocity / intensity, accents, ghost dynamics, humanized timing | ✅ | Humanization page + editor |
| Double-kick speed and patterns (16ths, 32nds, triplets, gallops, bursts...) | ✅ | Per section in the inspector |
| Alternating kicks, randomized variations | ✅ | |
| Number of kick hits | ✅ | Hit generator (1-64 hits, any spacing) |
| Triple-kick patterns | ✅ | *Triple-Kick Bursts* kick pattern |
| Independent left/right foot patterns | ✅ | Per section: alternating, lead on beats, doubles, single foot; hit generator: right only / left only; single-kick pattern |
| Snare: velocity, ghosts, accents, rolls, flams, double strokes, fills, variations | ✅ | |
| Hi-hat: open, closed, tight, pedal | ✅ | |
| Hi-hat foot splashes | ✅ | Hi-hat foot patterns (splashes on 2 and 4 or on the "and"), pedal chicks |
| Hi-hat opening patterns, subdivisions | ✅ | Opening patterns and subdivision per section |
| Toms: selection, fills, fast runs, transitions, combinations, velocity | ✅ | |
| Cymbals: crash, china, splash, ride, ride bell, accents | ✅ | |
| Cymbal chokes | ✅ | Endings, and choked stabs per section |

## 5. Beat generator

| Requirement | State |
|---|---|
| Genre, BPM, time signature, section, bars, complexity, difficulty, groove intensity, humanization, velocity variation | ✅ |
| Rhythmic density as its own control | ✅ automatable; tested to add riff-locked kicks and ghosts |
| Grooves, verses, choruses, intros, outros, breakdowns, bridges, blasts, double kick, fills, transitions, variations | ✅ |
| Musical phrasing (phrase roles, fills sized to the phrase and the next section) | ✅ |

## 6. Humanization (stage 1)

| Requirement | State |
|---|---|
| Timing, velocity, accents, ghost dynamics, kick and snare consistency, hi-hat articulation, cymbal accents, flams, rolls, groove, intensity | ✅ 13 independent controls, each tested for its effect |
| Profiles: Tight Studio, Technical Metal, Aggressive Metal, Natural Live, Machine-Tight, Loose Human | ✅ tested to order from tight to loose |
| Amount 0-100 % | ✅ 0 % is exactly the programmed part (test) |
| Musically intelligent, not random | ✅ correlated drift, metric shaping, phrase-aware roll crescendos, limb order kept, deterministic |
| All profiles valid in every genre | ✅ 22 genres x 6 profiles, every section checked playable |

## 7. MIDI editor

| Requirement | State |
|---|---|
| Lanes, velocity display, selection, drag, delete, duplicate (copy/paste), move, velocity, timing, quantize, grid resolution, preview | ✅ |
| Swing | ✅ | 50 % (straight) to 75 % (dotted), 67 % = triplet feel, on the selection or the whole section, any grid |

## 8. MIDI mapping

| Requirement | State |
|---|---|
| Presets: Superior Drummer 3, EZdrummer, General MIDI, Steven Slate Drums, Addictive Drums (and 150 others), custom | ✅ |
| Create, save, import, export, rename custom maps | ✅ |
| No single hard-coded mapping | ✅ |

## 9. Song arranger

| Requirement | State |
|---|---|
| Generate / regenerate sections independently, drag to reorder, duplicate, change length, edit hits, preview | ✅ |
| Export complete song and individual sections | ✅ |
| Tempo, timing and mapping kept across the arrangement | ✅ |

## 10. MIDI export

| Requirement | State |
|---|---|
| SMF type 0 and 1, split kick/snare/tom/cymbal/hi-hat tracks, tempo and meter, note lengths and velocities | ✅ round-trip tests |
| Opens in professional DAWs | 👤 |

## 11. Interface

| Requirement | State |
|---|---|
| Eleven clearly labelled sections | ✅ numbered sidebar, each page with a one-line purpose |
| Dark studio look, knobs, sliders, meters, visual feedback | ✅ |
| Tooltips | ✅ on controls; continuing to fill gaps |
| No non-functional buttons | ✅ every control on every page is wired; pages render in tests |

## 12. Preset and pattern library

| Requirement | State |
|---|---|
| Save, load, search user presets | ✅ (second tab of the Preset & Pattern Browser) |
| Library of original patterns, organized by genre/BPM/meter/difficulty/section/groove/technique | ✅ 367 factory patterns written by the engine from per-genre recipes; every one checked playable |
| Filtering, favorites, categories | ✅ word search, 7 filters, favorites, factory/mine; save your own patterns from any section |

## 13. Performance and audio engineering

| Requirement | State | Notes |
|---|---|---|
| No allocation in the audio callback | ✅ | MIDI buffer reused; playback data handed over with a hazard pointer so it is never freed on the audio thread |
| No audio-thread blocking | ✅ | No locks on the audio thread: playback data and preview-kit samples are handed over with hazard pointers and freed only on the message thread; the monitor feed is a lock-free ring |
| Thread-safe parameter updates | ✅ | Parameters are read on the message thread; the audio thread only sees immutable playback data |
| Reliable ordering, host sync, no stuck notes | ✅ | |
| Fast double kick and blasts without missing events | ✅ | Tested up to the engine's tempo extremes |
| pluginval strictness 5 | ✅ | Passes on macOS, Windows and Linux, and on the VST3 installed from the DMG and the Windows installer |

## 14-17. Repository, tests, installers, rules

| Requirement | State |
|---|---|
| Modular repository (engine, MIDI, genres, humanization, routing, mapping, editor, arranger, presets, UI, export, tests, installers, docs) | ✅ |
| Automated tests for the critical functions | ✅ engine unit + integration, CLI, plug-in tests; see [TESTING.md](TESTING.md) |
| macOS and Windows builds in CI | ✅ |
| Tested with real DAWs and drum instruments | 👤 not yet |
