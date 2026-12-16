// Note Communication command-line generator: full songs, single grooves, fills, regeneration, export and analysis.
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "notecomm/Analysis.h"
#include "notecomm/DrumMap.h"
#include "notecomm/Genre.h"
#include "notecomm/Meter.h"
#include "notecomm/Midi.h"
#include "notecomm/PatternLibrary.h"
#include "notecomm/Project.h"
#include "notecomm/Song.h"

using namespace nc;

namespace {

struct Args {
    std::string command;
    std::vector<std::string> positional;
    std::map<std::string, std::string> opts;
    bool has(const std::string& k) const { return opts.count(k) != 0; }
    std::string get(const std::string& k, const std::string& def = "") const {
        auto it = opts.find(k);
        return it == opts.end() ? def : it->second;
    }
    double num(const std::string& k, double def) const {
        auto it = opts.find(k);
        if (it == opts.end()) return def;
        try { return std::stod(it->second); } catch (...) { throw std::runtime_error("--" + k + " expects a number"); }
    }
};

Args parse(int argc, char** argv) {
    Args a;
    if (argc < 2) return a;
    a.command = argv[1];
    for (int i = 2; i < argc; ++i) {
        std::string s = argv[i];
        if (s.rfind("--", 0) == 0) {
            std::string k = s.substr(2), v = "1";
            auto eq = k.find('=');
            if (eq != std::string::npos) { v = k.substr(eq + 1); k = k.substr(0, eq); }
            else if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0 && k != "split" && k != "grid" &&
                     k != "no-double-pedal" && k != "clutch" && k != "left-foot-lead" && k != "no-ghosts" && k != "no-flams")
                v = argv[++i];
            a.opts[k] = v;
        } else if (s == "-o" && i + 1 < argc) {
            a.opts["out"] = argv[++i];
        } else {
            a.positional.push_back(s);
        }
    }
    return a;
}

void usage() {
    std::cout << R"(Note Communication — professional metal MIDI drum generator

USAGE
  notecomm  song     [settings] -o song.mid [--project song.mdm] [--length SECONDS]
  notecomm  groove   [settings] [part options] --bars N -o groove.mid
  notecomm  fill     [settings] --fill STYLE --beats N -o fill.mid
  notecomm  regen    --project song.mdm --section INDEX --op OP [-o song.mid]
  notecomm  export   --project song.mdm -o out.mid [--section INDEX]
  notecomm  analyze  file.mid [--map ID|file.mdmap] [--skill LEVEL]
  notecomm  show     --project song.mdm
  notecomm  tab      --project song.mdm --section INDEX [--from-bar N] [--bars N]
  notecomm  patterns [words] [--genre ID --section ID --groove ID --meter 7/8 --min-bpm N --max-bpm N]
  notecomm  pattern  ID -o file.mid [--map ID]       write one factory pattern
  notecomm  list     genres|grooves|blasts|kicks|feet|hat-open|hat-foot|fills|cymbals|maps|ops|sections
  notecomm  map      export ID -o file.mdmap | validate file.mdmap | show ID
  notecomm  preset   save --name NAME -o file.mdmpreset [settings]

SETTINGS
  --genre ID         death, thrash, black, techdeath, prog, djent, ... (see: list genres)
  --bpm N            tempo (default: genre default)
  --ts N/D           time signature, e.g. 4/4, 7/8, 6/8
  --skill LEVEL      intermediate | advanced | pro | extreme
  --seed N           random seed (same seed = same performance)
  --preset FILE      load generation settings from a preset file
  --intensity, --complexity, --difficulty, --double-bass, --blast-amount, --snare, --cymbals,
  --toms-activity, --fill-frequency, --fill-length, --fill-intensity, --fill-complexity   (0..1)
  --profile ID (tight_studio, technical_metal, aggressive_metal, natural_live, machine_tight, loose_human)
  --humanize 0..1    --tightness 0..1   --velocity-var 0..1   --timing-var 0..1   --no-ghosts --no-flams
  --racks N --floors N --no-double-pedal --clutch --left-foot-lead

PART OPTIONS (groove)
  --section TYPE  --groove ID  --blast-style ID  --kick ID  --cymbal ID  --cymbal-rate 1|2|4  --fill ID
  --feet ID (alternate, lead_on_beats, doubles, single_foot)   --hat-open ID   --hat-foot ID   --chokes

EXPORT
  --map ID|FILE      superior3 (default) | ssd5 | rsdrums | gm | path to .mdmap
  --format 0|1       standard MIDI file type (default 1)
  --split            separate kick / snare / hi-hat / cymbal / tom tracks (type 1)
  --grid             export quantized positions (no micro-timing)
  --channel N        override the map's MIDI channel
)";
}

SkillLevel parseSkill(const std::string& s) {
    if (s == "intermediate" || s == "0") return SkillLevel::Intermediate;
    if (s == "advanced" || s == "1") return SkillLevel::Advanced;
    if (s == "pro" || s == "professional" || s == "2") return SkillLevel::Professional;
    if (s == "extreme" || s == "3") return SkillLevel::ExtremeTechnical;
    throw std::runtime_error("unknown skill level: " + s);
}

GenerationSettings settingsFrom(const Args& a) {
    GenerationSettings s;
    if (a.has("preset")) s = loadPreset(a.get("preset"));
    if (a.has("genre")) {
        if (!genreFromId(a.get("genre"), s.genre)) throw std::runtime_error("unknown genre: " + a.get("genre") + " (see: notecomm list genres)");
        if (!a.has("bpm")) s.bpm = genreProfile(s.genre).bpmDefault;
    }
    s.bpm = a.num("bpm", s.bpm);
    if (s.bpm < 20 || s.bpm > 400) throw std::runtime_error("--bpm must be between 20 and 400");
    if (a.has("ts")) {
        std::string t = a.get("ts");
        auto sl = t.find('/');
        if (sl == std::string::npos) throw std::runtime_error("--ts expects N/D");
        s.timeSig = {std::stoi(t.substr(0, sl)), std::stoi(t.substr(sl + 1))};
        if (s.timeSig.num < 1 || s.timeSig.num > 32 || (s.timeSig.den != 2 && s.timeSig.den != 4 && s.timeSig.den != 8 && s.timeSig.den != 16))
            throw std::runtime_error("unsupported time signature " + t);
    }
    if (a.has("skill")) s.skill = parseSkill(a.get("skill"));
    if (a.has("seed")) s.seed = std::stoull(a.get("seed"));
    auto& c = s.controls;
    auto u = [&](const char* k, double& v) { v = std::clamp(a.num(k, v), 0.0, 1.0); };
    u("intensity", c.intensity); u("complexity", c.grooveComplexity); u("difficulty", c.technicalDifficulty);
    u("density", c.density); u("double-bass", c.doubleBass); u("blast-amount", c.blast); u("snare", c.snareComplexity); u("cymbals", c.cymbalActivity);
    u("toms-activity", c.tomActivity); u("fill-frequency", c.fillFrequency); u("fill-length", c.fillLength);
    u("fill-intensity", c.fillIntensity); u("fill-complexity", c.fillComplexity);
    if (a.has("profile")) {
        HumanizeProfile hp;
        if (!humanizeProfileFromId(a.get("profile"), hp)) throw std::runtime_error("unknown humanization profile: " + a.get("profile"));
        applyHumanizeProfile(hp, s.humanize);
    }
    u("humanize", s.humanize.amount); u("tightness", s.humanize.tightness);
    u("velocity-var", s.humanize.velocityVariation); u("timing-var", s.humanize.timingVariation);
    if (a.has("no-ghosts")) s.humanize.ghostNotes = false;
    if (a.has("no-flams")) s.humanize.flams = false;
    s.kit.rackToms = std::clamp(static_cast<int>(a.num("racks", s.kit.rackToms)), 1, 3);
    s.kit.floorToms = std::clamp(static_cast<int>(a.num("floors", s.kit.floorToms)), 0, 2);
    if (a.has("no-double-pedal")) s.kit.doublePedal = false;
    if (a.has("clutch")) s.kit.hiHatClutch = true;
    if (a.has("left-foot-lead")) s.leadRightFoot = false;
    return s;
}

SectionParams partFrom(const Args& a) {
    SectionParams p;
    if (a.has("groove") && !grooveStyleFromId(a.get("groove"), p.groove)) throw std::runtime_error("unknown groove: " + a.get("groove"));
    if (a.has("blast-style") && !blastStyleFromId(a.get("blast-style"), p.blast)) throw std::runtime_error("unknown blast: " + a.get("blast-style"));
    if (a.has("kick") && !kickPatternFromId(a.get("kick"), p.kick)) throw std::runtime_error("unknown kick pattern: " + a.get("kick"));
    if (a.has("cymbal") && !cymbalVoiceFromId(a.get("cymbal"), p.cymbal)) throw std::runtime_error("unknown cymbal: " + a.get("cymbal"));
    if (a.has("fill") && !fillStyleFromId(a.get("fill"), p.fill)) throw std::runtime_error("unknown fill: " + a.get("fill"));
    p.cymbalRate = static_cast<int>(a.num("cymbal-rate", 0));
    if (a.has("feet") && !footPatternFromId(a.get("feet"), p.footing)) throw std::runtime_error("unknown foot pattern: " + a.get("feet"));
    if (a.has("hat-open") && !hatOpeningFromId(a.get("hat-open"), p.hatOpening)) throw std::runtime_error("unknown hi-hat opening: " + a.get("hat-open"));
    if (a.has("hat-foot") && !hatFootFromId(a.get("hat-foot"), p.hatFoot)) throw std::runtime_error("unknown hi-hat foot: " + a.get("hat-foot"));
    p.chokes = a.has("chokes");
    return p;
}

DrumMap mapFrom(const Args& a, const std::string& fallbackId = "superior3") {
    std::string m = a.get("map", fallbackId);
    DrumMap map;
    bool isFactory = false;
    for (const auto& id : DrumMap::factoryIds()) if (id == m) isFactory = true;
    map = isFactory ? DrumMap::factory(m) : loadDrumMap(m);
    if (a.has("channel")) map.channel = std::clamp(static_cast<int>(a.num("channel", 10)), 1, 16);
    return map;
}

MidiExportOptions exportFrom(const Args& a) {
    MidiExportOptions o;
    o.format = static_cast<int>(a.num("format", 1));
    if (o.format != 0 && o.format != 1) throw std::runtime_error("--format must be 0 or 1");
    o.splitTracks = a.has("split");
    o.humanized = !a.has("grid");
    return o;
}

void writeMidiFile(const Song& song, const DrumMap& map, MidiExportOptions o, const std::string& path) {
    MidiExportStats st;
    auto bytes = exportMidi(song, map, o, &st);
    if (!writeFile(path, bytes)) throw std::runtime_error("cannot write " + path);
    std::cout << "wrote " << path << " (" << st.notesWritten << " notes, " << map.name << ", type " << o.format
              << (o.splitTracks ? ", split tracks" : "") << ")";
    if (st.notesSkippedUnmapped) std::cout << ", " << st.notesSkippedUnmapped << " unmapped notes skipped";
    std::cout << "\n";
}

void printSong(const Song& song) {
    std::cout << song.title << " — " << genreName(song.settings.genre) << ", " << song.settings.bpm << " BPM, "
              << song.settings.timeSig.num << "/" << song.settings.timeSig.den << ", " << skillName(song.settings.skill)
              << ", " << static_cast<int>(song.durationSeconds()) / 60 << ":" << (static_cast<int>(song.durationSeconds()) % 60 < 10 ? "0" : "")
              << static_cast<int>(song.durationSeconds()) % 60 << "\n";
    for (size_t i = 0; i < song.sections.size(); ++i) {
        const auto& s = song.sections[i];
        std::cout << "  [" << i << "] " << sectionTypeName(s.type) << " (" << s.bars << " bars";
        if (s.hasBpm) std::cout << ", " << s.bpm << " BPM";
        std::cout << ") " << s.summary << " — " << s.hits.size() << " notes";
        if (s.lastReport.limbsReassigned || s.lastReport.notesDropped)
            std::cout << " [limb fixes " << s.lastReport.limbsReassigned << ", dropped " << s.lastReport.notesDropped << "]";
        if (s.locked) std::cout << " (locked)";
        std::cout << "\n";
    }
}

int run(const Args& a) {
    const std::string& cmd = a.command;
    if (cmd.empty() || cmd == "help" || cmd == "--help" || cmd == "-h") { usage(); return 0; }

    if (cmd == "list") {
        std::string what = a.positional.empty() ? "" : a.positional[0];
        if (what == "genres") for (int i = 0; i < kGenreCount; ++i) {
            const auto& p = genreProfile(static_cast<Genre>(i));
            std::cout << genreId(static_cast<Genre>(i)) << "\t" << genreName(static_cast<Genre>(i)) << " (" << p.bpmMin << "-" << p.bpmMax << " BPM)\n";
        }
        else if (what == "grooves") for (int i = 0; i < kGrooveStyleCount; ++i) std::cout << grooveStyleId(static_cast<GrooveStyle>(i)) << "\t" << grooveStyleName(static_cast<GrooveStyle>(i)) << "\n";
        else if (what == "blasts") for (int i = 0; i < kBlastStyleCount; ++i) std::cout << blastStyleId(static_cast<BlastStyle>(i)) << "\t" << blastStyleName(static_cast<BlastStyle>(i)) << "\n";
        else if (what == "feet") for (int i = 0; i < kFootPatternCount; ++i) std::cout << footPatternId(static_cast<FootPattern>(i)) << "\t" << footPatternName(static_cast<FootPattern>(i)) << "\n";
        else if (what == "hat-open") for (int i = 0; i < kHatOpeningCount; ++i) std::cout << hatOpeningId(static_cast<HatOpening>(i)) << "\t" << hatOpeningName(static_cast<HatOpening>(i)) << "\n";
        else if (what == "hat-foot") for (int i = 0; i < kHatFootCount; ++i) std::cout << hatFootId(static_cast<HatFoot>(i)) << "\t" << hatFootName(static_cast<HatFoot>(i)) << "\n";
        else if (what == "kicks") for (int i = 0; i < kKickPatternCount; ++i) std::cout << kickPatternId(static_cast<KickPattern>(i)) << "\t" << kickPatternName(static_cast<KickPattern>(i)) << "\n";
        else if (what == "fills") for (int i = 0; i < kFillStyleCount; ++i) std::cout << fillStyleId(static_cast<FillStyle>(i)) << "\t" << fillStyleName(static_cast<FillStyle>(i)) << "\n";
        else if (what == "cymbals") for (int i = 0; i < 8; ++i) std::cout << cymbalVoiceId(static_cast<CymbalVoice>(i)) << "\n";
        else if (what == "sections") for (int i = 0; i < kSectionTypeCount; ++i) std::cout << sectionTypeId(static_cast<SectionType>(i)) << "\t" << sectionTypeName(static_cast<SectionType>(i)) << "\n";
        else if (what == "maps") for (const auto& m : DrumMap::factoryMaps()) std::cout << m.id << "\t" << m.name << "\n";
        else if (what == "ops") for (int i = 0; i <= static_cast<int>(VariationOp::Alternative); ++i) std::cout << variationOpId(static_cast<VariationOp>(i)) << "\n";
        else throw std::runtime_error("list what? genres|grooves|blasts|kicks|fills|cymbals|maps|ops|sections");
        return 0;
    }

    if (cmd == "song") {
        GenerationSettings s = settingsFrom(a);
        Song song = Generator::autoArrange(s, a.num("length", 0));
        song.mapping = a.get("map", "superior3");
        Generator::generateAll(song);
        printSong(song);
        if (a.has("project")) { saveProject(a.get("project"), song); std::cout << "saved project " << a.get("project") << "\n"; }
        if (a.has("out")) writeMidiFile(song, mapFrom(a), exportFrom(a), a.get("out"));
        return 0;
    }

    if (cmd == "patterns") {
        // Search the factory pattern library: words + optional --genre --section --groove --meter N/D --min-bpm --max-bpm.
        PatternQuery q;
        for (const auto& w : a.positional) q.text += w + " ";
        if (a.has("genre")) { Genre g; if (!genreFromId(a.get("genre"), g)) throw std::runtime_error("unknown genre"); q.genre = static_cast<int>(g); }
        if (a.has("section")) { SectionType t; if (!sectionTypeFromId(a.get("section"), t)) throw std::runtime_error("unknown section"); q.section = static_cast<int>(t); }
        if (a.has("groove")) { GrooveStyle g; if (!grooveStyleFromId(a.get("groove"), g)) throw std::runtime_error("unknown groove"); q.groove = static_cast<int>(g); }
        if (a.has("meter")) { const auto m = a.get("meter"); const auto sl = m.find('/'); q.meterNum = std::atoi(m.c_str()); q.meterDen = sl == std::string::npos ? 4 : std::atoi(m.c_str() + sl + 1); }
        q.bpmMin = a.num("min-bpm", 0);
        q.bpmMax = a.num("max-bpm", 1000);
        const auto& lib = factoryPatterns();
        const auto r = searchPatterns(lib, q);
        for (size_t i : r)
            std::cout << lib[i].id << "\t" << lib[i].name << "\t" << static_cast<int>(lib[i].bpm) << " BPM\t" << lib[i].timeSig.num << "/"
                      << lib[i].timeSig.den << "\t" << lib[i].bars << " bars\t" << skillName(lib[i].skill) << "\n";
        std::cout << r.size() << " of " << lib.size() << " patterns\n";
        return 0;
    }

    if (cmd == "pattern") {
        // Write one factory pattern as MIDI: notecomm pattern ID -o file.mid [--map ID]
        if (a.positional.empty()) throw std::runtime_error("pattern needs an id (see: notecomm patterns)");
        for (const auto& p : factoryPatterns()) {
            if (p.id != a.positional[0]) continue;
            Song song = patternSong(p, settingsFrom(a));
            printSong(song);
            if (a.has("out")) writeMidiFile(song, mapFrom(a), exportFrom(a), a.get("out"));
            return 0;
        }
        throw std::runtime_error("no pattern with id " + a.positional[0]);
    }

    if (cmd == "groove") {
        GenerationSettings s = settingsFrom(a);
        SectionType t = SectionType::Verse;
        if (a.has("section") && !sectionTypeFromId(a.get("section"), t)) throw std::runtime_error("unknown section type");
        SectionParams p = partFrom(a);
        p.fillAtEnd = !a.has("no-fill");
        Song song = Generator::singlePart(s, t, std::max(1, static_cast<int>(a.num("bars", 4))), p);
        Generator::generateAll(song);
        printSong(song);
        if (a.has("project")) saveProject(a.get("project"), song);
        if (a.has("out")) writeMidiFile(song, mapFrom(a), exportFrom(a), a.get("out"));
        return 0;
    }

    if (cmd == "fill") {
        GenerationSettings s = settingsFrom(a);
        SectionParams p = partFrom(a);
        p.fillPulses = std::max(1, static_cast<int>(a.num("beats", 2)));
        p.crashOnEntry = false;
        Song song = Generator::singlePart(s, SectionType::Verse, 1, p);
        Generator::generateAll(song);
        // Export just the fill (from where it starts to the end of the bar).
        const Meter meter(s.timeSig);
        const auto& pulses = meter.pulses();
        int k = std::min<int>(p.fillPulses, static_cast<int>(pulses.size()));
        MidiExportOptions o = exportFrom(a);
        o.rangeStart = pulses[pulses.size() - static_cast<size_t>(k)];
        o.rangeEnd = meter.barTicks();
        if (!a.has("out")) throw std::runtime_error("fill needs -o FILE");
        writeMidiFile(song, mapFrom(a), o, a.get("out"));
        return 0;
    }

    if (cmd == "tab") {
        if (!a.has("project")) throw std::runtime_error("tab needs --project FILE");
        Song song = loadProject(a.get("project"));
        int idx = static_cast<int>(a.num("section", 0));
        if (idx < 0 || idx >= static_cast<int>(song.sections.size())) throw std::runtime_error("--section out of range");
        const auto& sec = song.sections[static_cast<size_t>(idx)];
        int first = static_cast<int>(a.num("from-bar", 0));
        int bars = std::min(static_cast<int>(a.num("bars", 4)), sec.bars - first);
        std::cout << sectionTypeName(sec.type) << ": " << sec.summary << "\n";
        std::cout << asciiTab(sec.hits, song.timeSigOf(static_cast<size_t>(idx)), first, bars, static_cast<Tick>(a.num("step", 0)));
        return 0;
    }

    if (cmd == "regen" || cmd == "export" || cmd == "show") {
        if (!a.has("project")) throw std::runtime_error(cmd + " needs --project FILE");
        DrumMap custom;
        bool hasCustom = false;
        Song song = loadProject(a.get("project"), &custom, &hasCustom);
        if (cmd == "regen") {
            int idx = static_cast<int>(a.num("section", -1));
            if (idx < 0 || idx >= static_cast<int>(song.sections.size())) throw std::runtime_error("--section out of range");
            VariationOp op = VariationOp::NewVariation;
            if (a.has("op") && !variationOpFromId(a.get("op"), op)) throw std::runtime_error("unknown op (see: list ops)");
            Generator::applyVariation(song, static_cast<size_t>(idx), op);
            saveProject(a.get("project"), song, hasCustom ? &custom : nullptr);
            std::cout << "regenerated section " << idx << " (" << variationOpId(op) << ")\n";
        }
        printSong(song);
        if (a.has("out")) {
            MidiExportOptions o = exportFrom(a);
            if (cmd == "export" && a.has("section")) o.firstSection = o.lastSection = static_cast<int>(a.num("section", 0));
            DrumMap map = a.has("map") ? mapFrom(a) : (hasCustom ? custom : mapFrom(a, song.mapping));
            writeMidiFile(song, map, o, a.get("out"));
        }
        return 0;
    }

    if (cmd == "analyze") {
        if (a.positional.empty()) throw std::runtime_error("analyze needs a MIDI file");
        MidiFileInfo info = readMidi(readFileBytes(a.positional[0]));
        GenerationSettings s = settingsFrom(a);
        PerformanceAnalysis an = analyzeMidi(info, mapFrom(a), s.skill, s.kit);
        std::cout << "format " << info.format << ", " << info.trackCount << " track(s), PPQ " << info.ppq;
        if (!info.tempos.empty()) std::cout << ", " << info.tempos.front().bpm << " BPM";
        if (!info.meters.empty()) std::cout << ", " << info.meters.front().ts.num << "/" << info.meters.front().ts.den;
        std::cout << "\n" << an.text();
        return an.playability.playable() ? 0 : 2;
    }

    if (cmd == "map") {
        std::string sub = a.positional.empty() ? "" : a.positional[0];
        if (sub == "export" && a.positional.size() >= 2) {
            DrumMap m = DrumMap::factory(a.positional[1]);
            if (!a.has("out")) { std::cout << m.toJson().dump(2) << "\n"; return 0; }
            saveDrumMap(a.get("out"), m);
            std::cout << "wrote " << a.get("out") << "\n";
            return 0;
        }
        if ((sub == "validate" || sub == "show") && a.positional.size() >= 2) {
            DrumMap m;
            bool isFactory = false;
            for (const auto& id : DrumMap::factoryIds()) if (id == a.positional[1]) isFactory = true;
            m = isFactory ? DrumMap::factory(a.positional[1]) : loadDrumMap(a.positional[1]);
            std::cout << m.name << " (channel " << m.channel << ")\n";
            for (int i = 0; i < kArticulationCount; ++i) {
                auto art = static_cast<Articulation>(i);
                const auto& e = m[art];
                std::cout << "  " << articulationName(art) << ": ";
                if (e.note >= 0) std::cout << e.note << (e.label.empty() ? "" : " (" + e.label + ")") << (e.verified ? "" : " [unverified]");
                else std::cout << "-> " << m.noteFor(art) << " (fallback)";
                std::cout << "\n";
            }
            auto w = m.validate();
            for (const auto& x : w) std::cout << "warning: " << x << "\n";
            return w.empty() ? 0 : 2;
        }
        throw std::runtime_error("map export ID | map validate FILE | map show ID");
    }

    if (cmd == "preset") {
        std::string sub = a.positional.empty() ? "" : a.positional[0];
        if (sub != "save" || !a.has("out")) throw std::runtime_error("preset save --name NAME -o FILE [settings]");
        savePreset(a.get("out"), a.get("name", "My Preset"), settingsFrom(a));
        std::cout << "wrote " << a.get("out") << "\n";
        return 0;
    }

    std::cerr << "unknown command: " << cmd << "\n";
    usage();
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(parse(argc, argv));
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
