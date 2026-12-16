# Note Communication

**Metal MIDI drum generator for macOS and Windows: a VST3 plug-in that writes realistic metal drum performances and sends them as live MIDI to Superior Drummer 3, EZdrummer, Steven Slate Drums, GetGood Drums, Addictive Drums, Kontakt kits or any MIDI drum instrument, plus a standalone application.**

![Humanization page](docs/screenshots/04-humanization.png)

You pick a genre, a tempo and a drummer, generate a song or a single part, and Note Communication plays it into your drum instrument in sync with your DAW. Every hit is visible and editable. Changes to hits, velocities and humanization reach the drum instrument from the next note the playhead reaches, without stopping playback.

The generation engine is a dependency-free C++17 library shared by the plug-in, the standalone application and a command-line tool. It began as the engine of [Metalidim](https://github.com/vfxchris581/Metalidim) and is developed here as a dedicated MIDI generator.

## The eleven pages

| # | Page | What it does |
|---|---|---|
| 1 | Main Beat Generator | Genre, tempo, meter, skill, song length, part type and bars, complexity, difficulty, rhythmic density, double bass, blasts, cymbals, toms, fills, humanization amount, velocity variation. Generate a song, a part, or a new take |
| 2 | Genre Selection | 22 genres: Heavy, Traditional, Speed, Thrash, Power, Symphonic, Groove, Nu, Industrial, Doom, Sludge, Death, Melodic Death, Technical Death, Black, Grindcore, Hardcore, Metalcore, Deathcore, Djent, Progressive, Modern. Each has its own grooves (incl. shuffle and hip-hop bounce), blasts, double bass, fills, tempo range, feel and song form |
| 3 | Drum Control Center | Kick, snare, hi-hat, toms and cymbals each in their own column: how much they are used, the selected section's settings for that drum (kick pattern incl. triple and single kick, feet, hi-hat opening and foot splashes, subdivision, fills, choked stabs), a test button per sound, mute, solo and its MIDI note; a **hit generator** (any drum, 1-64 hits, spacing, start, velocity, accents, crescendo, feet); kit configuration |
| 4 | Humanization | Six drummer profiles, an amount from 0 to 100 %, and 13 independent controls: tightness, timing drift, groove feel, velocity variation, accent strength, ghost notes, intensity, kick consistency, snare consistency, hi-hat articulation, cymbal accents, flam width, roll crescendo. Live performance preview |
| 5 | MIDI Editor | Drum lanes with velocity lane: select, move, add, delete, copy/paste, change velocity and timing, quantize with strength, grid resolution, humanize selection, mute/solo lanes, undo |
| 6 | MIDI Routing | MIDI output on/off, channel 1-16, drum map, DAW transport and tempo sync, loop, and a live monitor of every note sent |
| 7 | Song Arranger | Auto-arrange a song or build it section by section: drag to reorder, resize, insert, duplicate, delete, lock, regenerate, variations |
| 8 | MIDI Mapping | 150 drum-library maps (Superior Drummer 3, EZdrummer, SSD5, GetGood, Addictive Drums, Kontakt libraries, GM...), edit any note, test each sound, save/import/export/rename your own maps, import Cubase/Studio One/Reaper maps |
| 9 | Preset & Pattern Browser | **367 original factory patterns** across all genres (grooves, blasts, double bass, breakdowns, intros, fills, odd meters, shuffles), your own patterns saved from any section, search, filters (genre, section, groove, difficulty, meter, tempo, source), favorites, preview, insert / replace / loop / export; generation presets in a second tab |
| 10 | MIDI Export | SMF type 0/1, whole song, section, fill or one drum group, single or split kick/snare/hi-hat/cymbal/tom tracks, performed or on the grid, drag and drop into the DAW |
| 11 | Settings | Built-in preview kit or your own samples, and its mixer |

More: [what each genre plays](docs/ARCHITECTURE.md), the [drum maps](docs/MAPPINGS.md), [routing in each DAW](docs/DAW_GUIDE.md), [sample kits](docs/KITS.md).

## Development status

The spec this project is built against is tracked item by item in **[docs/CHECKLIST.md](docs/CHECKLIST.md)**: what is done and tested, what is partial, and what is still to do. Nothing is marked verified in a DAW or with a drum library until a person has checked it.

## Download

GitHub **Releases** carry the macOS DMG (universal: Apple Silicon and Intel) and the Windows installer (Windows 10/11 x64). Both contain the VST3 plug-in and the standalone app. Builds of every push to `main` are attached to the *macOS DMG* and *Windows installer* workflow runs. See [docs/INSTALL.md](docs/INSTALL.md) and [docs/SIGNING.md](docs/SIGNING.md).

## Build from source

Requirements: CMake 3.22+, a C++17 compiler (Xcode 14+, Visual Studio 2022, GCC 11+/Clang 14+). JUCE 8.0.4 is downloaded automatically.

```bash
# Engine, command-line tool and tests only (no JUCE needed)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

# VST3 plug-in + standalone application + plug-in tests
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNOTECOMM_BUILD_APP=ON
cmake --build build --config Release --parallel
#   → build/app/NoteCommunication_artefacts/Release/VST3/Note Communication.vst3
#   → build/app/NoteCommunication_artefacts/Release/Standalone/Note Communication(.app/.exe)
ctest --test-dir build -C Release --output-on-failure   # on Linux: xvfb-run -a ctest ...
```

macOS universal binary: add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Local JUCE checkout: `-DNOTECOMM_JUCE_DIR=/path/to/JUCE`. Linux packages: `libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev`.

## Command line

```bash
notecomm song --genre death --bpm 210 --skill pro --profile technical_metal -o song.mid --project song.mdm --map superior3
notecomm groove --genre black --groove blast --blast-style gravity --bars 8 -o blast.mid
notecomm groove --genre death --groove doublebass --kick triples --feet alternate --hat-foot quarters --chokes -o triples.mid
notecomm fill --genre techdeath --fill technical --beats 4 --map ssd5 -o fill.mid
notecomm regen --project song.mdm --section 3 --op heavier -o song.mid
notecomm analyze song.mid --map superior3 --skill pro        # statistics + playability check
notecomm patterns gravity blast                # search the pattern library
notecomm pattern techdeath-verse-gravity-blast-220-4-4-2 -o gravity.mid
notecomm list genres|grooves|blasts|kicks|fills|maps|ops
```

## Repository layout

```
engine/      generation engine: genres, grooves, double bass, blasts, fills, drummer physics,
             humanization and profiles, drum maps, MIDI files, projects (no JUCE)
app/src/     plug-in processor (real-time MIDI scheduling), editor, the eleven pages
app/tests/   plug-in tests: the real processor and editor, headless
tests/       engine unit and integration tests
cli/         command-line tool
installer/   macOS DMG notes, Windows Inno Setup script
.github/     CI: tests, VST3 validation (pluginval), macOS DMG, Windows installer, releases
docs/        architecture, checklist, testing, DAW guide, maps, kits, signing
```

## Documentation

- [Development checklist](docs/CHECKLIST.md)
- [Installation](docs/INSTALL.md) · [Code signing](docs/SIGNING.md)
- [Routing the MIDI output in Cubase, Nuendo, Studio One, Reaper, Ableton Live, FL Studio](docs/DAW_GUIDE.md)
- [Drum maps](docs/MAPPINGS.md) · [Preview kit and samples](docs/KITS.md)
- [Architecture, generation and humanization](docs/ARCHITECTURE.md)
- [Testing and what is not yet verified](docs/TESTING.md)
- [Third-party material](docs/THIRD_PARTY.md)

## License

The repository does not contain a licence file yet. JUCE is used under its AGPLv3 licence (or a commercial JUCE licence). Publishing binaries under AGPLv3 means publishing the corresponding source under a compatible licence, or obtaining a commercial JUCE licence. See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).
