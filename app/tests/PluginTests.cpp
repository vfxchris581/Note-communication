// Plugin integration tests: run the real NoteCommProcessor (the same class the VST3 and the
// standalone app use) headlessly. Checks MIDI output timing against the generated song, host
// tempo/transport sync, loop handling, state save/restore and renders a UI snapshot.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <functional>
#include <cstdlib>
#include <iostream>
#include <set>

#include "../src/KitEditor.h"
#include "notecomm/Editing.h"
#include "notecomm/PatternLibrary.h"
#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include "notecomm/Midi.h"
#include "notecomm/Project.h"

using namespace nc;

namespace {
int failures = 0;
#define EXPECT(cond, msg) do { if (!(cond)) { ++failures; std::cout << "[FAIL] " << msg << " (" #cond ")\n"; } else std::cout << "[ OK ] " << msg << "\n"; } while (0)

struct FakeHost : juce::AudioPlayHead {
    double bpm = 150, ppq = 0;
    bool playing = true;
    int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(bpm);
        p.setPpqPosition(ppq);
        p.setIsPlaying(playing);
        p.setTimeSignature(TimeSignature{num, den});
        return p;
    }
};

struct Collected { std::vector<std::pair<double, int>> ons; double peak = 0; };  // (seconds, note)

Collected run(NoteCommProcessor& p, double seconds, double sr, int block, FakeHost* host) {
    Collected c;
    juce::AudioBuffer<float> buf(2, block);
    const int blocks = static_cast<int>(seconds * sr / block);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        if (host) p.setPlayHead(host);
        (midi.clear(), p.processBlock(buf, midi));
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) c.ons.push_back({(b * block + m.samplePosition) / sr, m.getMessage().getNoteNumber()});
        c.peak = std::max(c.peak, static_cast<double>(buf.getMagnitude(0, block)));
        if (host) host->ppq += block / sr * host->bpm / 60.0;
    }
    return c;
}

// Writes a mono 48 kHz WAV filled with a constant value (an easy fingerprint to detect in the output).
void writeDc(const juce::File& f, float value, int samples = 4800) {
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(new juce::FileOutputStream(f), 48000, 1, 24, {}, 0));
    juce::AudioBuffer<float> b(1, samples);
    for (int i = 0; i < samples; ++i) b.setSample(0, i, value);
    w->writeFromAudioSampleBuffer(b, 0, samples);
}

// Triggers one articulation through the processor and returns the first output sample value.
float hitValue(NoteCommProcessor& p, Articulation a, int vel, double sr, int block) {
    (void)sr;
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    (midi.clear(), p.processBlock(buf, midi));  // flush previous voices' choke state
    p.audition(a, vel);
    (midi.clear(), p.processBlock(buf, midi));
    const float v = buf.getSample(0, 0);
    for (int i = 0; i < 20; ++i) (midi.clear(), p.processBlock(buf, midi));  // let the hit finish before the next one
    return v;
}

// Triggers one articulation and returns output sample `idx` (channel `ch`) of the block with the hit.
float hitAt(NoteCommProcessor& p, Articulation a, int idx, int block, int ch = 0) {
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    (midi.clear(), p.processBlock(buf, midi));
    p.audition(a, 127);
    (midi.clear(), p.processBlock(buf, midi));
    const float v = buf.getSample(ch, idx);
    for (int i = 0; i < 20; ++i) (midi.clear(), p.processBlock(buf, midi));
    return v;
}

bool waitForKit(NoteCommProcessor& p) {
    for (int i = 0; i < 200; ++i) {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        if (!p.sampleKitStatus().startsWith("Loading")) return true;
    }
    return false;
}
}  // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000;
    const int block = 480;

    // 1. Internal transport (standalone-style playback).
    {
        NoteCommProcessor p;
        p.state.song.settings.genre = Genre::Death;
        p.state.song.settings.bpm = 180;
        p.state.song.settings.seed = 77;
        p.state.song = Generator::autoArrange(p.state.song.settings, 30);
        Generator::generateAll(p.state.song);
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.play(0);
        auto c = run(p, 5.0, sr, block, nullptr);
        // Expected: every mapped hit whose time is < 5 s.
        auto hits = Generator::flatten(p.state.song);
        int expected = 0;
        for (const auto& h : hits) if (ticksToSeconds(h.tick, 180) < 5.0 - 0.011 && p.state.map.noteFor(h.art) >= 0) ++expected;
        EXPECT(std::abs(static_cast<int>(c.ons.size()) - expected) <= 3, "internal playback emits the song's notes (" << c.ons.size() << " vs " << expected << ")");
        // Timing: every note-on lands on a hit of the same note at the same time (sample accurate).
        double maxErr = 0;
        for (const auto& on : c.ons) {
            double best = 1e9;
            for (const auto& h : hits)
                if (p.state.map.noteFor(h.art) == on.second) best = std::min(best, std::abs(on.first - ticksToSeconds(h.tick, 180)));
            if (best > 0.002) std::cout << "   off: note " << on.second << " at " << on.first << "s, nearest hit " << best * 1000 << " ms away\n";
            maxErr = std::max(maxErr, best);
        }
        EXPECT(maxErr < 0.002, "note timing accurate to sample level (max error " << maxErr * 1000 << " ms)");
        EXPECT(c.peak > 0.01, "preview kit produces audio");
        p.stop();
        auto after = run(p, 0.2, sr, block, nullptr);
        EXPECT(after.ons.empty(), "stop silences MIDI output");
    }

    // 2. Host sync: follows DAW PPQ position and tempo (including a tempo change mid-way).
    {
        NoteCommProcessor p;
        p.state.song.settings.seed = 3;
        p.state.song = Generator::singlePart(p.state.song.settings, SectionType::Verse, 8, SectionParams{});
        Generator::generateAll(p.state.song);
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = true;
        FakeHost host;
        host.bpm = 120;
        host.ppq = 4.0;  // start at bar 2
        // processBlock treats the processor as a plugin (wrapperType is undefined in this harness).
        auto c = run(p, 2.0, sr, block, &host);
        auto hits = Generator::flatten(p.state.song);
        int expected = 0;
        for (const auto& h : hits)
            if (h.tick >= 4 * kPPQ && h.tick < 8 * kPPQ - 10 && p.state.map.noteFor(h.art) >= 0) ++expected;
        EXPECT(std::abs(static_cast<int>(c.ons.size()) - expected) <= 3, "host-synced playback starts at the DAW position (" << c.ons.size() << " vs " << expected << ")");
        // Tempo change: at 240 BPM the same bar takes half the time.
        host.bpm = 240;
        auto d = run(p, 1.0, sr, block, &host);
        int expected2 = 0;
        for (const auto& h : hits)
            if (h.tick >= 8 * kPPQ - 10 && h.tick < 12 * kPPQ - 10 && p.state.map.noteFor(h.art) >= 0) ++expected2;
        EXPECT(std::abs(static_cast<int>(d.ons.size()) - expected2) <= 3, "follows DAW tempo changes (" << d.ons.size() << " vs " << expected2 << ")");
        host.playing = false;
        auto e = run(p, 0.3, sr, block, &host);
        EXPECT(e.ons.empty(), "DAW stop stops output");
        p.state.song.settings.bpm = 0;
        p.syncTempoFromHost = true;
    }

    // 3. Loop: looping the selected section wraps without hanging notes.
    {
        NoteCommProcessor p;
        p.state.song = Generator::autoArrange(p.state.song.settings, 20);
        Generator::generateAll(p.state.song);
        p.state.selectedSection = 1;
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.loopSelection = true;
        p.play(p.state.song.sectionStart(1));
        const double secLen = ticksToSeconds(p.state.song.sectionLength(1), p.state.song.bpmOf(1));
        auto c = run(p, secLen * 2.5, sr, block, nullptr);
        auto first = c.ons.empty() ? -1 : c.ons.front().second;
        int repeatsOfFirst = 0;
        for (auto& on : c.ons) if (on.second == first) ++repeatsOfFirst;
        EXPECT(repeatsOfFirst >= 3, "loop repeats the section");
        EXPECT(p.internalPlaying.load(), "loop keeps playing past the section end");
    }

    // 4. State save/restore (what DAWs do when saving and reopening a project).
    {
        NoteCommProcessor a;
        a.state.song.settings.genre = Genre::TechDeath;
        a.state.song.settings.seed = 999;
        a.state.song = Generator::autoArrange(a.state.song.settings, 40);
        Generator::generateAll(a.state.song);
        a.state.setMap(DrumMap::factory("ssd5"));
        a.state.muted[static_cast<size_t>(Articulation::China)] = true;
        a.params.getParameter("intensity")->setValueNotifyingHost(0.33f);
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        NoteCommProcessor b;
        b.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        auto ea = exportMidi(a.state.song, a.state.map, MidiExportOptions{});
        auto eb = exportMidi(b.state.song, b.state.map, MidiExportOptions{});
        EXPECT(ea == eb, "restored state exports byte-identical MIDI");
        EXPECT(b.state.map.id == "ssd5", "drum map restored");
        EXPECT(b.state.muted[static_cast<size_t>(Articulation::China)], "mute state restored");
        EXPECT(std::abs(b.params.getRawParameterValue("intensity")->load() - 0.33f) < 1e-4f, "automation parameter restored");
        // Garbage state must not crash or wipe the song.
        const char junk[] = "not json";
        b.setStateInformation(junk, sizeof(junk));
        EXPECT(!b.state.song.sections.empty(), "corrupt state is ignored safely");
    }

    // 5. Standalone and plugin share one engine: same settings + seed → same MIDI as the CLI/engine.
    {
        GenerationSettings s;
        s.genre = Genre::Black;
        s.seed = 4242;
        Song viaEngine = Generator::autoArrange(s, 60);
        Generator::generateAll(viaEngine);
        NoteCommProcessor p;
        p.state.song.settings = s;
        p.state.generateNewSong(60);
        auto m = DrumMap::factory("superior3");
        viaEngine.title = p.state.song.title;
        EXPECT(exportMidi(viaEngine, m, MidiExportOptions{}) == exportMidi(p.state.song, m, MidiExportOptions{}),
               "plugin generation is identical to the shared engine");
    }


    // 7. Built-in kit: every drum sounds, decays, and stays numerically sane.
    {
        NoteCommProcessor p;
        p.prepareToPlay(sr, block);
        p.followHost = false;
        bool allSound = true, allDecay = true, sane = true;
        for (int i = 0; i < kArticulationCount; ++i) {
            const auto a = static_cast<Articulation>(i);
            if (a == Articulation::Crash1Choke || a == Articulation::Crash2Choke) continue;
            p.audition(a, 120);
            juce::AudioBuffer<float> buf(2, block);
            double first = 0, late = 0;
            for (int b = 0; b < 400; ++b) {  // 4 seconds
                juce::MidiBuffer midi;
                (midi.clear(), p.processBlock(buf, midi));
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < block; ++k) if (!std::isfinite(buf.getSample(c, k))) sane = false;
                const double mag = buf.getMagnitude(0, block);
                if (b < 10) first = std::max(first, mag);
                if (b > 380) late = std::max(late, mag);
                if (mag > 4.0) sane = false;
            }
            if (first < 0.01) { allSound = false; std::cout << "   silent: " << articulationName(a) << "\n"; }
            // Cymbals ring for several seconds; drums must be gone.
            const bool cymbal = groupOf(a) == TrackGroup::Cymbals;
            if (late > first * (cymbal ? 0.25 : 0.05)) { allDecay = false; std::cout << "   no decay: " << articulationName(a) << "\n"; }
        }
        EXPECT(allSound, "every built-in drum makes sound");
        EXPECT(allDecay, "every built-in drum decays");
        EXPECT(sane, "built-in kit output is finite and bounded");
        // Closing the hi-hat chokes an open hat (fresh processor, no room tail).
    }
    {
        NoteCommProcessor p;
        p.prepareToPlay(sr, block);
        p.setRoomReturn(0);
        p.audition(Articulation::HiHatOpen, 120);
        juce::AudioBuffer<float> buf(2, block);
        juce::MidiBuffer midi;
        for (int b = 0; b < 5; ++b) (midi.clear(), p.processBlock(buf, midi));
        p.previewKit = true;
        p.audition(Articulation::HiHatPedal, 1);
        for (int b = 0; b < 8; ++b) (midi.clear(), p.processBlock(buf, midi));
        double tail = 0;
        for (int b = 0; b < 10; ++b) { (midi.clear(), p.processBlock(buf, midi)); tail = std::max(tail, static_cast<double>(buf.getMagnitude(0, block))); }
        EXPECT(tail < 0.01, "closed hat chokes the open hat (tail " << tail << ")");
    }

    // 8. Sample kits: folder import, velocity layers, round robins, gap filling, missing files, state.
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("metalidim-kit-test");
        dir.deleteRecursively();
        writeDc(dir.getChildFile("Kick/Kick_v1.wav"), 0.10f);
        writeDc(dir.getChildFile("Kick/Kick_v2.wav"), 0.50f);
        writeDc(dir.getChildFile("Snare Center rr1.wav"), 0.21f);
        writeDc(dir.getChildFile("Snare Center rr2.wav"), 0.22f);
        writeDc(dir.getChildFile("Snare Center rr3.wav"), 0.23f);
        writeDc(dir.getChildFile("HH Closed.wav"), 0.30f);
        writeDc(dir.getChildFile("Guitar riff.wav"), 0.9f);
        NoteCommProcessor p;
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.params.getParameter("previewVolume")->setValueNotifyingHost(1.0f);
        juce::String rep;
        EXPECT(KitEditor::importFolder(p, dir, rep), "folder import: " << rep);
        EXPECT(waitForKit(p), "kit loads in the background");
        EXPECT(p.useSampleKit.load(), "imported kit becomes the active sound");
        EXPECT(rep.contains("Guitar riff"), "unrecognised files are reported");
        p.setRoomReturn(0);
        // Velocity layers: soft hit plays v1, hard hit plays v2 (single-layer scaling within a layer).
        const float soft = hitValue(p, Articulation::Kick, 20, sr, block);
        const float hard = hitValue(p, Articulation::Kick, 127, sr, block);
        // Two layers: 1-63 and 64-127. At the top of a layer the sample plays at (velHi/127)^0.35.
        const float softExpected = 0.10f * std::pow(63.0f / 127.0f, 0.35f) * (0.62f + 0.38f * 19.0f / 62.0f);
        EXPECT(std::abs(soft - softExpected) < 0.005f, "soft kick plays the soft layer (" << soft << " vs " << softExpected << ")");
        EXPECT(std::abs(hard - 0.50f) < 0.005f, "hard kick plays the hard layer (" << hard << ")");
        // Round robins: never the same sample twice in a row, all of them used.
        std::set<int> used;
        int prev = -1;
        bool repeated = false;
        for (int i = 0; i < 30; ++i) {
            const float v = hitValue(p, Articulation::SnareCenter, 127, sr, block);
            const int id = static_cast<int>(std::lround(v * 100.0f));
            if (id == prev) repeated = true;
            prev = id;
            used.insert(id);
        }
        EXPECT(!repeated, "round robin never repeats the same sample");
        EXPECT(used.size() == 3, "all round robins are used (" << used.size() << ")");
        // Ghost notes fall back to the snare samples; toms (no samples) use the built-in kit.
        const float ghost = hitValue(p, Articulation::SnareGhost, 127, sr, block);
        EXPECT(ghost > 0.2f && ghost < 0.24f, "snare ghost falls back to the snare samples");
        p.fillGapsWithSynth = true;
        juce::AudioBuffer<float> buf(2, block);
        juce::MidiBuffer midi;
        p.audition(Articulation::FloorTom1, 127);
        double tom = 0;
        for (int b = 0; b < 5; ++b) { (midi.clear(), p.processBlock(buf, midi)); tom = std::max(tom, static_cast<double>(buf.getMagnitude(0, block))); }
        EXPECT(tom > 0.01, "drums without samples are filled by the built-in kit");
        // Mix: +6 dB gain on the hi-hat doubles it.
        auto def = p.sampleKitDef();
        def[Articulation::HiHatClosed].gainDb = 6.0206;
        p.loadSampleKit(def);
        waitForKit(p);
        p.stop();  // silence the ringing tom before measuring
        (midi.clear(), p.processBlock(buf, midi));
        const float hat = hitValue(p, Articulation::HiHatClosed, 127, sr, block);
        EXPECT(std::abs(hat - 0.60f) < 0.02f, "per-drum gain applies (" << hat << ")");
        // Saved with the project and restored (e.g. reopening a DAW session).
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        NoteCommProcessor q;
        q.prepareToPlay(sr, block);
        q.params.getParameter("previewVolume")->setValueNotifyingHost(1.0f);
        q.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        waitForKit(q);
        q.setRoomReturn(0);
        EXPECT(q.useSampleKit.load() && q.hasSampleKit(), "sample kit restored from state");
        const float restored = hitValue(q, Articulation::Kick, 127, sr, block);
        EXPECT(std::abs(restored - 0.50f) < 0.005f, "restored kit plays the same samples (" << restored << ")");
        // A missing sample file is reported and does not break playback.
        def[Articulation::Tom1].layers.push_back({1, 127, {dir.getChildFile("deleted.wav").getFullPathName().toStdString()}});
        p.loadSampleKit(def);
        waitForKit(p);
        EXPECT(p.sampleKitStatus().contains("missing"), "missing samples are reported: " << p.sampleKitStatus());
        // Saving a kit file and opening it again (relative paths).
        auto kitFile = dir.getChildFile("Test.mdmkit");
        saveTextFile(kitFile.getFullPathName().toStdString(), def.toJson(dir.getFullPathName().toStdString()).dump(2));
        juce::String err;
        NoteCommProcessor r;
        r.prepareToPlay(sr, block);
        EXPECT(KitEditor::openKitFile(r, kitFile, err), "kit file opens " << err);
        waitForKit(r);
        EXPECT(r.sampleKitDef().sampleCount() == def.sampleCount(), "kit file round trip");
        dir.deleteRecursively();
    }

    // 9. Mixing console: fader, mute, solo, pan, polarity, filters, dynamics, room send, state.
    {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("metalidim-mixer-test");
        dir.deleteRecursively();
        writeDc(dir.getChildFile("Kick.wav"), 0.40f);
        writeDc(dir.getChildFile("Snare Center.wav"), 0.30f);
        NoteCommProcessor p;
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.params.getParameter("previewVolume")->setValueNotifyingHost(1.0f);
        juce::String rep;
        KitEditor::importFolder(p, dir, rep);
        waitForKit(p);
        p.fillGapsWithSynth = false;
        p.setRoomReturn(0);
        auto& kick = p.mixer.params[mix::Kick];
        auto near = [](float a, float b, float tol) { return std::abs(a - b) < tol; };
        EXPECT(mix::stripOf(Articulation::FloorTom2) == mix::Floor2 && mix::stripOf(Articulation::Stack) == mix::China &&
                   mix::stripOf(Articulation::HiHatPedal) == mix::HiHat && mix::stripOf(Articulation::Splash) == mix::Crash,
               "drums are routed to their channels");
        EXPECT(near(hitAt(p, Articulation::Kick, 100, block), 0.40f, 0.005f), "flat console is transparent");
        kick.fader = -6.0206f;
        EXPECT(near(hitAt(p, Articulation::Kick, 100, block), 0.20f, 0.005f), "fader -6 dB halves the kick");
        kick.fader = 0;
        kick.mute = true;
        EXPECT(std::abs(hitAt(p, Articulation::Kick, 100, block)) < 1e-4f, "mute silences the channel");
        kick.mute = false;
        p.mixer.params[mix::Snare].solo = true;
        EXPECT(std::abs(hitAt(p, Articulation::Kick, 100, block)) < 1e-4f, "solo on snare silences the kick");
        EXPECT(near(hitAt(p, Articulation::SnareCenter, 100, block), 0.30f, 0.005f), "soloed snare plays");
        p.mixer.params[mix::Snare].solo = false;
        kick.pan = 1.0f;
        EXPECT(std::abs(hitAt(p, Articulation::Kick, 100, block, 0)) < 1e-4f && near(hitAt(p, Articulation::Kick, 100, block, 1), 0.40f, 0.005f),
               "hard-right pan");
        kick.pan = 0;
        kick.phase = true;
        EXPECT(near(hitAt(p, Articulation::Kick, 100, block), -0.40f, 0.005f), "polarity invert");
        kick.phase = false;
        kick.hpf = 200;
        EXPECT(std::abs(hitAt(p, Articulation::Kick, 470, block)) < 0.03f, "high-pass removes DC");
        kick.hpf = 20;
        kick.low = 6.0206f;
        const float shelf = hitAt(p, Articulation::Kick, 470, block);
        EXPECT(shelf > 0.65f && shelf < 0.85f, "low shelf +6 dB boosts lows (" << shelf << ")");
        kick.low = 0;
        kick.gate = -6;  // 0.4 is below -6 dBFS: gate stays shut
        EXPECT(std::abs(hitAt(p, Articulation::Kick, 470, block)) < 0.01f, "gate closes below threshold");
        kick.gate = -20;
        EXPECT(near(hitAt(p, Articulation::Kick, 470, block), 0.40f, 0.01f), "gate opens above threshold");
        kick.gate = -80;
        kick.comp = 1.0f;
        const float comp = hitAt(p, Articulation::Kick, 470, block);
        EXPECT(comp > 0.12f && comp < 0.3f && p.mixer.meters[mix::Kick].gr.load() > 10, "compressor reduces the level (" << comp << ")");
        kick.comp = 0;
        // Room send: the kick's send feeds the reverb return.
        auto energy = [&] {
            juce::AudioBuffer<float> buf(2, block);
            juce::MidiBuffer midi;
            p.stop();
            for (int i = 0; i < 30; ++i) (midi.clear(), p.processBlock(buf, midi));
            p.audition(Articulation::Kick, 127);
            double e = 0;
            for (int i = 0; i < 60; ++i) { (midi.clear(), p.processBlock(buf, midi)); e += buf.getRMSLevel(0, 0, block); }
            return e;
        };
        p.mixer.params[mix::Room].fader = 0;
        kick.send = -60;
        const double dry = energy();
        kick.send = 0;
        const double wet = energy();
        EXPECT(wet > dry * 1.2, "room send adds reverb (" << wet << " vs " << dry << ")");
        // Saved with the session.
        kick.fader = -3.5f; kick.mid = -4; kick.midFreq = 450; p.mixer.params[mix::Master].comp = 0.4f; p.mixer.params[mix::China].mute = true;
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        NoteCommProcessor q;
        q.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        EXPECT(near(q.mixer.params[mix::Kick].fader.load(), -3.5f, 1e-4f) && near(q.mixer.params[mix::Kick].midFreq.load(), 450, 1e-3f) &&
                   near(q.mixer.params[mix::Master].comp.load(), 0.4f, 1e-4f) && q.mixer.params[mix::China].mute.load(),
               "mixer settings restored from state");
        dir.deleteRecursively();
    }
    {
        // Metal preset on the built-in kit: every drum stays finite and within the limiter.
        NoteCommProcessor p;
        p.prepareToPlay(sr, block);
        p.params.getParameter("previewVolume")->setValueNotifyingHost(1.0f);
        p.mixer.loadMetalPreset();
        juce::AudioBuffer<float> buf(2, block);
        juce::MidiBuffer midi;
        bool ok = true;
        double peak = 0;
        for (int i = 0; i < kArticulationCount; ++i) {
            p.audition(static_cast<Articulation>(i), 127);
            for (int b = 0; b < 6; ++b) {
                (midi.clear(), p.processBlock(buf, midi));
                const auto m = static_cast<double>(buf.getMagnitude(0, block));
                if (!std::isfinite(m)) ok = false;
                peak = std::max(peak, m);
            }
        }
        EXPECT(ok && peak <= 1.0 && peak > 0.05, "metal mix preset is loud, finite and limited (peak " << peak << ")");
    }

    // 6. The three-kick example: three kick hits in the editor reach the drum instrument as three
    //    note-ons, and a velocity edited during playback is what the instrument receives.
    {
        NoteCommProcessor p;
        p.state.generateSingleGroove(SectionType::Verse, 2);
        auto& sec = p.state.song.sections[0];
        sec.hits.clear();
        for (int i = 0; i < 3; ++i) {
            Hit h;
            h.tick = h.gridTick = i * kPPQ;
            h.art = Articulation::Kick;
            h.limb = Limb::RightFoot;
            h.velocity = h.baseVelocity = 100;
            h.flags = kFlagUser;
            sec.hits.push_back(h);
        }
        p.state.setMidiChannel(10);
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.play(0);
        const int kick = p.state.map.noteFor(Articulation::Kick);
        // Play the first beat, then lower the third kick's velocity while playing.
        std::vector<std::pair<int, int>> got;  // (note, velocity)
        auto collect = [&](double secs) {
            juce::AudioBuffer<float> buf(2, block);
            const int blocks = static_cast<int>(secs * sr / block);
            for (int k = 0; k < blocks; ++k) {
                juce::MidiBuffer midi;
                p.processBlock(buf, midi);
                for (const auto m : midi)
                    if (m.getMessage().isNoteOn()) {
                        got.push_back({m.getMessage().getNoteNumber(), m.getMessage().getVelocity()});
                        EXPECT(m.getMessage().getChannel() == 10, "kick sent on the map's channel");
                    }
            }
        };
        const double beat = 60.0 / p.state.song.bpmOf(0);
        collect(beat * 0.5);
        p.state.perform("Velocity", [](Song& s) { s.sections[0].hits[2].velocity = 37; });
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);  // change message → playback rebuilt
        collect(beat * 3.0);
        int kicks = 0;
        for (auto& [n, v] : got) if (n == kick) ++kicks;
        EXPECT(kicks == 3 && got.size() == 3, "three kick hits give exactly three kick note-ons (" << got.size() << ")");
        EXPECT(got.size() == 3 && got[0].second == 100 && got[2].second == 37, "velocity changed during playback is sent for the upcoming hit");
        EXPECT(p.monitor.totalSent() == 3, "MIDI monitor saw every note sent (" << p.monitor.totalSent() << ")");
        // A different channel is used from the next note and survives a save.
        p.state.setMidiChannel(3);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        p.play(0);
        int ch3 = 0;
        juce::AudioBuffer<float> buf(2, block);
        for (int k = 0; k < static_cast<int>(beat * sr / block) + 2; ++k) {
            juce::MidiBuffer midi;
            p.processBlock(buf, midi);
            for (const auto m : midi) if (m.getMessage().isNoteOn() && m.getMessage().getChannel() == 3) ++ch3;
        }
        EXPECT(ch3 >= 1, "MIDI channel change applies to the next notes");
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        NoteCommProcessor q;
        q.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        EXPECT(q.state.map.channel == 3, "MIDI channel restored from the DAW project");
    }

    // 6b. Hit generator and per-drum section settings reach the MIDI output during playback:
    //     a 4-hit kick run with a crescendo, and a choked crash stab with the map's choke note.
    {
        NoteCommProcessor p;
        p.state.generateSingleGroove(SectionType::Verse, 2);
        p.state.perform("clear", [](Song& s) { s.sections[0].hits.clear(); });
        edit::HitRun run;
        run.art = Articulation::Kick;
        run.count = 4;
        run.start = 0;
        run.spacing = kSixteenth;
        run.velocity = 80;
        run.crescendo = 40;
        p.state.perform("run", [&](Song& s) { edit::addRun(s.sections[0].hits, run, p.state.song.sectionLength(0)); });
        edit::HitRun stab;
        stab.art = Articulation::Crash1;
        stab.count = 1;
        stab.start = kPPQ;
        stab.velocity = 120;
        stab.accentEvery = 1;
        stab.accentBoost = 0;
        p.state.perform("stab", [&](Song& s) {
            edit::addRun(s.sections[0].hits, stab, p.state.song.sectionLength(0));
            Hit c;
            c.tick = c.gridTick = kPPQ + kEighth;
            c.art = Articulation::Crash1Choke;
            c.limb = Limb::RightHand;
            c.velocity = c.baseVelocity = 90;
            c.flags = kFlagUser;
            s.sections[0].hits.push_back(c);
            sortHits(s.sections[0].hits);
        });
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.play(0);
        std::vector<std::pair<int, int>> got;
        juce::AudioBuffer<float> buf(2, block);
        const double beat = 60.0 / p.state.song.bpmOf(0);
        for (int k = 0; k < static_cast<int>(beat * 2.0 * sr / block); ++k) {
            juce::MidiBuffer midi;
            p.processBlock(buf, midi);
            for (const auto m : midi)
                if (m.getMessage().isNoteOn()) got.push_back({m.getMessage().getNoteNumber(), m.getMessage().getVelocity()});
        }
        const int kick = p.state.map.noteFor(Articulation::Kick), crash = p.state.map.noteFor(Articulation::Crash1),
                  choke = p.state.map.noteFor(Articulation::Crash1Choke);
        std::vector<int> kv;
        int crashes = 0, chokes = 0;
        for (auto& [n, v] : got) {
            if (n == kick) kv.push_back(v);
            crashes += n == crash;
            chokes += choke >= 0 && n == choke;
        }
        EXPECT(kv.size() == 4 && kv.front() == 80 && kv.back() == 120, "4-hit kick run with crescendo 80 -> 120 sent (" << kv.size() << ")");
        EXPECT(crashes == 1, "crash stab sent");
        EXPECT(choke < 0 || chokes == 1, "choke sent on the map's choke note " << choke);
    }

    // 6c. Pattern library: insert a factory pattern, play it, save a section as a user pattern,
    //     find it again from a fresh state (file on disk), favorites persist, delete it.
    {
        NoteCommProcessor p;
        p.state.song.settings.seed = 12;
        p.state.generateNewSong(40);
        const size_t n = p.state.song.sections.size();
        PatternQuery q;
        q.text = "nu metal bounce";
        const auto lib = p.state.allPatterns();
        const auto r = searchPatterns(lib, q);
        EXPECT(!r.empty(), "nu metal bounce patterns found (" << r.size() << ")");
        p.state.selectSection(0);
        p.state.insertPattern(lib[r[0]], false);
        EXPECT(p.state.song.sections.size() == n + 1 && p.state.selectedSection == 1, "pattern inserted after the selected section and selected");
        EXPECT(p.state.song.sections[1].locked && p.state.song.bpmOf(1) == lib[r[0]].bpm, "inserted pattern locked at its own tempo");
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.play(p.state.song.sectionStart(1));
        int notes = 0;
        juce::AudioBuffer<float> buf(2, block);
        for (int k = 0; k < 100; ++k) {
            juce::MidiBuffer midi;
            p.processBlock(buf, midi);
            for (const auto m : midi) notes += m.getMessage().isNoteOn();
        }
        EXPECT(notes > 5, "inserted pattern plays (" << notes << " notes in 1 s)");
        p.state.undo.undo();
        EXPECT(p.state.song.sections.size() == n, "undo removes the inserted pattern");
        // User pattern round trip through the file.
        const juce::String name = "Test Pattern " + juce::String(juce::Time::currentTimeMillis());
        EXPECT(p.state.saveSectionAsPattern(1, name, "test, tmp"), "section saved as a pattern");
        std::string id;
        {
            AppState fresh;
            for (const auto& u : fresh.userPatterns) if (juce::String(u.name) == name) id = u.id;
            EXPECT(!id.empty(), "user pattern loaded from disk by a new instance");
            fresh.setFavorite(id, true);
        }
        {
            AppState fresh;
            EXPECT(fresh.favoritePatterns.count(id) == 1, "favorite remembered");
            EXPECT(fresh.deleteUserPattern(id), "user pattern deleted");
            fresh.setFavorite(id, false);
        }
        AppState after;
        bool gone = true;
        for (const auto& u : after.userPatterns) gone &= u.id != id;
        EXPECT(gone, "deleted pattern stays deleted");
    }

    // 6d. External MIDI clock: Start + 24 clocks per quarter at 120 BPM drive playback; notes land
    //     where the clock says; Stop silences; Song Position Pointer locates.
    {
        NoteCommProcessor p;
        p.state.generateSingleGroove(SectionType::Verse, 4);
        p.state.perform("clear", [](Song& s) { s.sections[0].hits.clear(); });
        edit::HitRun run;  // a kick on every beat of 4 bars
        run.art = Articulation::Kick;
        run.count = 16;
        run.spacing = kPPQ;
        p.state.perform("kicks", [&](Song& s) { edit::addRun(s.sections[0].hits, run, p.state.song.sectionLength(0)); });
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.followMidiClock = true;
        const double clockBpm = 120.0;
        const double samplesPerClock = sr * 60.0 / clockBpm / 24.0;
        double nextClock = 0;
        int64_t sample = 0;
        std::vector<int64_t> kickAt;
        const int kick = p.state.map.noteFor(Articulation::Kick);
        auto runFor = [&](double seconds, bool clocks, std::vector<juce::MidiMessage> atStart = {}) {
            juce::AudioBuffer<float> buf(2, block);
            const int blocks = static_cast<int>(seconds * sr / block);
            for (int k = 0; k < blocks; ++k) {
                juce::MidiBuffer midi;
                if (k == 0) for (auto& m : atStart) midi.addEvent(m, 0);
                while (clocks && nextClock < static_cast<double>(sample + block)) {
                    const int pos = juce::jmax(0, static_cast<int>(nextClock - static_cast<double>(sample)));
                    midi.addEvent(juce::MidiMessage::midiClock(), juce::jmin(block - 1, juce::jmax(1, pos)));
                    nextClock += samplesPerClock;
                }
                p.processBlock(buf, midi);
                for (const auto m : midi)
                    if (m.getMessage().isNoteOn() && m.getMessage().getNoteNumber() == kick) kickAt.push_back(sample + m.samplePosition);
                sample += block;
            }
        };
        runFor(0.5, true);  // clock running, no Start yet: nothing plays
        EXPECT(kickAt.empty(), "nothing plays before Start");
        nextClock = static_cast<double>(sample) + 10;
        const int64_t startSample = sample + 10;
        runFor(2.05, true, {juce::MidiMessage::midiStart()});
        EXPECT(std::abs(p.clockBpm.load() - 120.0) < 1.0, "clock tempo measured (" << p.clockBpm.load() << " BPM)");
        EXPECT(kickAt.size() == 5, "Start + 2 s of clock at 120 BPM plays the kicks on beats 1-5 (" << kickAt.size() << ")");
        bool onTime = kickAt.size() == 5;
        for (size_t i = 0; i < kickAt.size(); ++i) {
            const double expect = static_cast<double>(startSample) + static_cast<double>(i) * sr * 0.5;
            onTime &= std::abs(static_cast<double>(kickAt[i]) - expect) < sr * 0.004;
        }
        EXPECT(onTime, "kicks follow the clock within 4 ms");
        const size_t before = kickAt.size();
        runFor(1.0, false, {juce::MidiMessage::midiStop()});
        EXPECT(kickAt.size() == before, "Stop silences the output");
        // Song position pointer to beat 13 (16th 48), then Continue.
        nextClock = static_cast<double>(sample) + 10;
        runFor(0.3, true, {juce::MidiMessage::songPositionPointer(48), juce::MidiMessage::midiContinue()});
        EXPECT(kickAt.size() == before + 1, "Song Position + Continue plays from the new position (" << kickAt.size() - before << ")");
        EXPECT(p.playheadTick.load() >= 12 * kPPQ && p.playheadTick.load() < 13 * kPPQ, "playhead located to beat 13 (" << p.playheadTick.load() << ")");
    }

    // Waits (dispatching messages) until `cond` holds or `ms` pass; slow CI machines need longer.
    auto waitFor = [](const std::function<bool()>& cond, int ms = 5000) {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(ms);
        while (!cond() && juce::Time::getMillisecondCounter() < end) juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        return cond();
    };

    // 7. Humanization profiles from the host: choosing a profile by automation sets every control,
    //    re-performs the notes at once and the change is heard without stopping.
    {
        NoteCommProcessor p;
        p.state.song.settings.genre = Genre::Thrash;
        p.state.song.settings.seed = 5;
        p.state.generateNewSong(40);
        auto* prof = dynamic_cast<juce::AudioParameterChoice*>(p.params.getParameter("humanizeProfile"));
        EXPECT(prof != nullptr && prof->choices.size() == kHumanizeProfileCount, "humanization profile parameter exists");
        auto velocities = [&]() {
            std::vector<int> v;
            for (const auto& h : Generator::flatten(p.state.song)) v.push_back(h.velocity);
            return v;
        };
        auto offsets = [&]() {
            double s = 0;
            const auto hits = Generator::flatten(p.state.song);
            for (const auto& h : hits) s += std::abs(static_cast<double>(h.tick - h.gridTick));
            return s / static_cast<double>(hits.size());
        };
        p.state.song.settings.humanize.amount = 1.0;
        prof->setValueNotifyingHost(prof->convertTo0to1(static_cast<float>(HumanizeProfile::MachineTight)));
        waitFor([&] { return p.state.song.settings.humanize.profile == HumanizeProfile::MachineTight; });  // plug-in timer picks up host automation
        EXPECT(p.state.song.settings.humanize.profile == HumanizeProfile::MachineTight, "host chose Machine-Tight");
        EXPECT(std::abs(p.params.getRawParameterValue("kickConsistency")->load() - 1.0f) < 1e-3f, "profile updated the individual parameters");
        const double tight = offsets();
        const auto velTight = velocities();
        prof->setValueNotifyingHost(prof->convertTo0to1(static_cast<float>(HumanizeProfile::LooseHuman)));
        waitFor([&] { return p.state.song.settings.humanize.profile == HumanizeProfile::LooseHuman; });
        const double loose = offsets();
        EXPECT(loose > tight * 3 && loose > 5, "Loose Human re-performed the song live (" << loose << " vs " << tight << " ticks)");
        EXPECT(velocities() != velTight, "velocities changed with the profile");
        // Moving one control by automation makes the profile Custom.
        p.params.getParameter("flamWidth")->setValueNotifyingHost(0.03f);
        waitFor([&] { return std::abs(p.state.song.settings.humanize.flamWidth - 0.03) < 1e-3; });
        EXPECT(p.state.song.settings.humanize.profile == HumanizeProfile::Custom && prof->getIndex() == 0, "edited control → Custom profile");
        EXPECT(std::abs(p.state.song.settings.humanize.flamWidth - 0.03) < 1e-3, "flam width automation applied");
        // Saved with the project.
        juce::MemoryBlock mb;
        p.getStateInformation(mb);
        NoteCommProcessor q;
        q.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        EXPECT(q.state.song.settings.humanize.profile == HumanizeProfile::Custom &&
                   std::abs(q.state.song.settings.humanize.flamWidth - 0.03) < 1e-3,
               "humanization restored from the DAW project");
    }

    // 8. Every page renders (and screenshots for the documentation).
    {
        juce::File shots;
        for (int i = 1; i + 1 < argc; ++i) if (juce::String(argv[i]) == "--screenshots") shots = juce::File::getCurrentWorkingDirectory().getChildFile(argv[i + 1]);
        if (shots != juce::File()) shots.createDirectory();
        NoteCommProcessor p;
        p.state.song.settings.genre = Genre::Death;
        p.state.song.settings.seed = 7;
        p.state.generateNewSong(180);
        p.state.selectSection(1);
        p.prepareToPlay(sr, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        auto* editor = dynamic_cast<NoteCommEditor*>(ed.get());
        EXPECT(editor != nullptr, "editor is the paged editor");
        ed->setSize(1480, 900);
        // Some MIDI so the monitor and activity light have something to show.
        p.rebuildPlayback();
        p.followHost = false;
        p.play(p.state.song.sectionStart(1));
        juce::AudioBuffer<float> buf(2, block);
        for (int b = 0; b < 300; ++b) { juce::MidiBuffer midi; p.processBlock(buf, midi); }
        EXPECT(p.monitor.totalSent() > 10, "notes sent before the screenshots (" << p.monitor.totalSent() << ")");
        for (int i = 0; i < kPageCount && editor; ++i) {
            const auto id = static_cast<PageId>(i);
            editor->showPage(id);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(150);
            EXPECT(editor->currentPage() == id && editor->page(id)->isVisible(), "page " << pageTitle(id) << " shows");
            auto img = ed->createComponentSnapshot(ed->getLocalBounds());
            EXPECT(img.isValid() && img.getWidth() == 1480, "page " << pageTitle(id) << " renders");
            if (shots != juce::File()) {
                juce::String name = juce::String(i + 1).paddedLeft('0', 2) + "-" + juce::String(pageTitle(id)).toLowerCase().replace("&", "and").replaceCharacter(' ', '-') + ".png";
                juce::FileOutputStream fos(shots.getChildFile(name));
                if (fos.openedOk()) { fos.setPosition(0); fos.truncate(); juce::PNGImageFormat().writeImageToStream(img, fos); }
            }
        }
        p.stop();
    }

    // Optional: render a demo of the built-in kit (NOTECOMM_RENDER=path.wav).
    if (const char* out = std::getenv("NOTECOMM_RENDER")) {
        NoteCommProcessor p;
        auto& st = p.state.song.settings;
        st.genre = Genre::Death;
        st.bpm = 190;
        st.seed = 21;
        st.skill = SkillLevel::Professional;
        p.state.song = Generator::autoArrange(st, 0);
        // Intro → verse → chorus → breakdown → ending, shortened for a demo.
        Song demo;
        demo.settings = st;
        for (auto t : {SectionType::Intro, SectionType::Verse, SectionType::Chorus, SectionType::Breakdown, SectionType::Ending})
            demo.addSection(t, t == SectionType::Ending ? 1 : 4);
        demo.sections[1].params.groove = GrooveStyle::Blast;
        demo.sections[1].params.blast = BlastStyle::Traditional;
        demo.sections[2].params.groove = GrooveStyle::DoubleBass;
        demo.sections[2].params.kick = KickPattern::Straight16;
        demo.sections[3].params.groove = GrooveStyle::Breakdown;
        Generator::generateAll(demo);
        p.state.song = demo;
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.params.getParameter("previewVolume")->setValueNotifyingHost(0.55f);
        p.play(0);
        const double secs = demo.durationSeconds() + 2.5;
        juce::AudioBuffer<float> all(2, static_cast<int>(secs * sr));
        juce::AudioBuffer<float> buf(2, block);
        for (int pos = 0; pos + block <= all.getNumSamples(); pos += block) {
            juce::MidiBuffer midi;
            p.processBlock(buf, midi);
            for (int c = 0; c < 2; ++c) all.copyFrom(c, pos, buf, c, 0, block);
        }
        const float peak = all.getMagnitude(0, all.getNumSamples());
        if (peak > 0.98f) all.applyGain(0.98f / peak);
        juce::File f(out);
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(new juce::FileOutputStream(f), sr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples());
        std::cout << "rendered " << f.getFullPathName() << " (" << secs << " s, peak " << peak << ")\n";
    }

    if (std::getenv("NOTECOMM_LEVELS")) {
        for (int i = 0; i < kArticulationCount; ++i) {
            const auto a = static_cast<Articulation>(i);
            NoteCommProcessor p;
            p.prepareToPlay(sr, block);
            p.setRoomReturn(0);
            p.params.getParameter("previewVolume")->setValueNotifyingHost(1.0f);
            p.audition(a, 110);
            juce::AudioBuffer<float> buf(2, block);
            double peak = 0, energy = 0;
            for (int b = 0; b < 30; ++b) {
                juce::MidiBuffer midi;
                p.processBlock(buf, midi);
                peak = std::max(peak, static_cast<double>(buf.getMagnitude(0, block)));
                for (int k = 0; k < block; ++k) energy += buf.getSample(0, k) * buf.getSample(0, k);
            }
            std::cout << "LEVEL " << articulationName(a) << " peak " << juce::Decibels::gainToDecibels(peak) << " dB, rms300ms "
                      << juce::Decibels::gainToDecibels(std::sqrt(energy / (30.0 * block))) << " dB\n";
        }
    }

    std::cout << (failures ? "FAILED: " : "ALL PASSED: ") << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
