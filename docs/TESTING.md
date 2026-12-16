# Testing and validation

Run everything locally:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DNOTECOMM_BUILD_APP=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure      # Linux: xvfb-run -a ctest ...
build/app/NoteCommPluginTests --screenshots shots           # also writes a PNG of every page
```

## Automated suites

| Suite | What it checks |
|---|---|
| `notecomm_unit_tests` | Ids and enums, deterministic RNG, meters, JSON, the physical drummer model, the humanizer, **humanization profiles** (ids, apply/match, defaults), **amount** (0 % is the programmed part for every profile, effect grows with the amount), **profile order** (Machine-Tight < Technical < Tight Studio < Natural Live < Loose in timing and kick dynamics; Aggressive loudest), **every genre with every profile at 100 %** gives valid, playable songs, **every control's effect** (kick and snare consistency flatten dynamics, accent contrast, ghost level stays below 60, hi-hat shoulder/tip shaping, cymbal accents, flam spacing, roll crescendo towards the landing, groove-feel lay-back, intensity), drum maps, MIDI type 0/1 round trips, projects and presets (including old files without profiles), editing operations |
| `notecomm_integration_tests` | 264 full songs (22 genres x 4 skills x 3 seeds), tempo extremes, 10 meters, kit variants; every section inside its bounds, no duplicates, valid velocities, quiet ghosts, only existing kit pieces, no closed hats under left-foot kicks, physically playable before and after humanization; every groove, blast, kick pattern and fill style; genre style signatures; determinism; arrangement; variations |
| Genre tests (unit) | The six genres added in 1.2: names and tempo ranges; the Shuffle groove (triplet-grid cymbal and kicks, backbeat or half-time snare on 3 when slow) and the Bounce groove (16th hats, syncopated kicks, backbeat); each genre's groove vocabulary over 8 songs; every new genre differs from all other genres |
| Pattern tests (unit) | Library size and coverage per genre, groove, skill, meter, blast, kick and fill; every factory pattern renders a valid, playable part, deterministically; fill/blast patterns contain what they say; user patterns round-trip through JSON with their notes; every search filter; insert and replace in a song |
| CLI tests | Generate a song, regenerate a section, export a fill with a library map, validate a map |
| `NoteCommPluginTests` | The real plug-in processor and editor, headless: <br>• internal playback emits the song's notes with sample-accurate timing (< 1 ms) and stop silences the output<br>• host sync: starts at the DAW position, follows tempo changes, stops with the transport, loops<br>• **three kick hits give exactly three kick note-ons on the map's channel**<br>• **a velocity edited during playback is the one sent for the upcoming hit**<br>• **the MIDI monitor records every note sent**<br>• **a MIDI channel change applies to the next notes and is restored from the DAW project**<br>• **host automation of the humanization profile sets every control and re-performs the song live; moving one control makes the profile Custom; restored from the DAW project**<br>• state save/restore gives identical MIDI; corrupt state is ignored<br>• preview kit: every sound, chokes, sample import, velocity layers, round robins, mixer<br>• **a 4-hit kick run with a crescendo and a choked crash stab reach the MIDI output**<br>• **external MIDI clock: nothing before Start; tempo measured; kicks follow a 120 BPM clock within 4 ms; Stop silences; Song Position + Continue locates**<br>• **an inserted library pattern plays; undo removes it; a section saved as a pattern is found again from disk; favorites persist; deleting works**<br>• **every one of the eleven pages shows and renders** |
| pluginval (strictness 5) | Tracktion's validator on the built VST3 on macOS, Windows and Linux, and on the VST3 installed from the DMG and from the Windows installer |
| Installer tests | macOS: universal binary check (arm64 + x86_64), DMG mounted, VST3 installed from it and validated. Windows: silent install, files in place, installed VST3 validated, uninstall removes everything |

## Not yet verified by a person

Nothing below is claimed to work until someone has checked it:

- Loading the VST3 in Cubase, Nuendo, Studio One, Reaper, Ableton Live and FL Studio and routing its MIDI output to a drum instrument in each.
- Playing through Superior Drummer 3, EZdrummer, Steven Slate Drums, GetGood Drums, Addictive Drums and Kontakt libraries with the matching maps. The maps come from published layouts ([MAPPINGS.md](MAPPINGS.md)); kit-specific layouts can differ.
- Exported MIDI files opened in those DAWs.
- Listening tests of the generated parts and the humanization profiles by drummers and producers.
- The standalone application with real MIDI ports (IAC Driver, loopMIDI, hardware).

### Manual DAW checklist

1. The plug-in scans and loads; the editor opens, resizes and every page works.
2. Generate a song; with *Follow DAW* playback is in time at 2-3 tempos and after a tempo change.
3. Route MIDI out to the drum library; on the Drum Control Center page every sound button hits the right sound (fix the map on the MIDI Mapping page if not, then save it).
4. While the DAW plays: change a velocity in the MIDI Editor and switch humanization profiles; the drum library follows from the next note. The MIDI Routing monitor lists the notes.
5. Change the MIDI channel; the library still plays (or stops, if it listens to one channel only).
6. Drag *Whole song*, *Selected section*, *Fill* and a single drum group into the arrangement; split-track drop.
7. Save the DAW project, close, reopen: same song, map, channel, humanization and settings.
