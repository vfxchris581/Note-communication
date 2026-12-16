#include "notecomm/PatternLibrary.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "Patterns.h"
#include "notecomm/Genre.h"
#include "notecomm/Performance.h"
#include "notecomm/Random.h"

namespace nc {

namespace {

std::string lower(std::string s) {
    for (auto& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

std::string slug(const std::string& s) {
    std::string o;
    for (char ch : lower(s)) {
        if (std::isalnum(static_cast<unsigned char>(ch))) o += ch;
        else if (!o.empty() && o.back() != '-') o += '-';
    }
    while (!o.empty() && o.back() == '-') o.pop_back();
    return o;
}

// Indices of the `n` largest positive weights (skipping index 0 = Auto), largest first.
template <size_t N>
std::vector<int> top(const std::array<double, N>& w, size_t n, double minWeight = 0.5) {
    std::vector<int> idx;
    for (size_t i = 1; i < N; ++i) if (w[i] >= minWeight) idx.push_back(static_cast<int>(i));
    std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return w[static_cast<size_t>(a)] > w[static_cast<size_t>(b)]; });
    if (idx.size() > n) idx.resize(n);
    return idx;
}

bool extremeGenre(Genre g) {
    return g == Genre::Death || g == Genre::TechDeath || g == Genre::Black || g == Genre::Grindcore || g == Genre::Deathcore ||
           g == Genre::MeloDeath || g == Genre::Modern;
}
bool oddMeterGenre(Genre g) { return g == Genre::Progressive || g == Genre::Djent || g == Genre::TechDeath || g == Genre::Modern; }

class Builder {
public:
    std::vector<PatternInfo> list;
    std::map<std::string, int> used;

    PatternInfo& add(Genre g, SectionType sec, GrooveStyle groove, const std::string& technique, double bpm, SkillLevel sk,
                     int bars, TimeSignature ts = {4, 4}) {
        PatternInfo p;
        p.genre = g;
        p.section = sec;
        p.groove = groove;
        p.technique = technique;
        p.bpm = std::round(bpm);
        p.skill = sk;
        p.bars = bars;
        p.timeSig = ts;
        p.params.groove = groove;
        p.params.fillAtEnd = false;
        std::string id = std::string(genreId(g)) + "-" + sectionTypeId(sec) + "-" + slug(technique) + "-" + std::to_string(static_cast<int>(p.bpm)) +
                         "-" + std::to_string(ts.num) + "-" + std::to_string(ts.den) + "-" + std::to_string(static_cast<int>(sk));
        const int n = used[id]++;
        if (n > 0) id += "-" + std::to_string(n + 1);
        p.id = id;
        p.seed = hashString(id);
        p.name = std::string(genreName(g)) + " " + sectionTypeName(sec) + ": " + technique;
        if (ts.num != 4 || ts.den != 4) p.name += " in " + std::to_string(ts.num) + "/" + std::to_string(ts.den);
        p.tags = {genreId(g), grooveStyleId(groove), skillName(sk)};
        list.push_back(p);
        return list.back();
    }
};

std::vector<PatternInfo> buildFactory() {
    Builder b;
    using GS = GrooveStyle;
    using SK = SkillLevel;
    for (int gi = 0; gi < kGenreCount; ++gi) {
        const Genre g = static_cast<Genre>(gi);
        const auto& prof = genreProfile(g);
        const double lo = prof.bpmMin, hi = prof.bpmMax, def = prof.bpmDefault;
        const auto& gw = prof.grooveWeights;
        const SK main = extremeGenre(g) ? SK::Professional : SK::Advanced;

        // Signature grooves: the genre's four most used non-blast, non-breakdown grooves, each
        // as a verse / chorus / pre-chorus / bridge part at the genre's tempo.
        std::array<double, kGrooveStyleCount> grooveOnly = gw;
        grooveOnly[static_cast<size_t>(GS::Blast)] = 0;
        grooveOnly[static_cast<size_t>(GS::Breakdown)] = 0;
        const SectionType roles[] = {SectionType::Verse, SectionType::Chorus, SectionType::PreChorus, SectionType::Bridge};
        const auto grooves = top(grooveOnly, 4);
        for (size_t k = 0; k < grooves.size(); ++k) {
            const auto gs = static_cast<GS>(grooves[k]);
            auto& p = b.add(g, roles[k], gs, grooveStyleName(gs), k == 1 ? std::min(hi, def * 1.05) : def, main, 4);
            p.params.crashOnEntry = k == 1;
            if (gs == GS::DoubleBass || gs == GS::Gallop) p.controls.doubleBass = 0.7;
        }
        // The main groove for beginners (slower, simpler) and, for fast styles, a top-speed take.
        if (!grooves.empty()) {
            const auto gs = static_cast<GS>(grooves[0]);
            auto& easy = b.add(g, SectionType::Verse, gs, std::string(grooveStyleName(gs)) + " (easy)", lo + (def - lo) * 0.4, SK::Intermediate, 4);
            easy.controls.intensity = 0.5;
            easy.controls.grooveComplexity = 0.25;
            easy.controls.technicalDifficulty = 0.15;
            easy.controls.density = 0.35;
            easy.tags.push_back("beginner");
            auto& fast = b.add(g, SectionType::Verse, gs, std::string(grooveStyleName(gs)) + " (fast)", def + (hi - def) * 0.7,
                               extremeGenre(g) ? SK::ExtremeTechnical : SK::Professional, 4);
            fast.controls.intensity = 0.9;
            fast.controls.grooveComplexity = 0.7;
            fast.controls.technicalDifficulty = 0.8;
        }
        // Blast beats: the genre's two favourite blast types.
        if (gw[static_cast<size_t>(GS::Blast)] >= 1.0) {
            for (int bi : top(prof.blastWeights, extremeGenre(g) ? 3 : 1)) {
                const auto bs = static_cast<BlastStyle>(bi);
                std::string tech = blastStyleName(bs);
                if (tech.find("Blast") == std::string::npos) tech += " blast";
                auto& p = b.add(g, SectionType::Verse, GS::Blast, tech, def, main, 2);
                p.params.blast = bs;
                p.controls.blast = 0.8;
                p.tags.push_back("blast");
            }
        }
        // Double bass: the genre's favourite kick patterns over a backbeat.
        if (gw[static_cast<size_t>(GS::DoubleBass)] + gw[static_cast<size_t>(GS::Gallop)] >= 1.0) {
            for (int ki : top(prof.kickWeights, 3, 1.0)) {
                const auto kp = static_cast<KickPattern>(ki);
                auto& p = b.add(g, SectionType::Chorus, GS::DoubleBass, std::string(kickPatternName(kp)) + " double bass", def, main, 2);
                p.params.kick = kp;
                p.controls.doubleBass = 0.8;
                p.tags.push_back("double bass");
            }
        }
        // Breakdown.
        if (gw[static_cast<size_t>(GS::Breakdown)] >= 1.0) {
            auto& p = b.add(g, SectionType::Breakdown, GS::Breakdown, "Breakdown", std::max(lo, def * 0.75), main, 4);
            p.params.crashOnEntry = true;
            auto& c = b.add(g, SectionType::Breakdown, GS::Breakdown, "Breakdown, choked stabs", std::max(lo, def * 0.75), main, 4);
            c.params.chokes = true;
            c.params.cymbal = CymbalVoice::Crash;
            c.tags.push_back("choke");
        }
        // Intro: tom groove or half-time build.
        {
            const auto gs = gw[static_cast<size_t>(GS::TomGroove)] >= gw[static_cast<size_t>(GS::HalfTime)] ? GS::TomGroove : GS::HalfTime;
            auto& p = b.add(g, SectionType::Intro, gs, std::string(grooveStyleName(gs)) + " intro", def, main, 4);
            p.controls.tomActivity = 0.7;
            p.params.crashOnEntry = true;
        }
        // Fills: one full bar each, the genre's three favourite fill styles.
        for (int fi : top(prof.fillWeights, 3)) {
            const auto fs = static_cast<FillStyle>(fi);
            if (fs == FillStyle::Ending) continue;
            auto& p = b.add(g, SectionType::Verse, grooves.empty() ? GS::StraightBeat : static_cast<GS>(grooves[0]),
                            std::string(fillStyleName(fs)) + (std::string(fillStyleName(fs)).find("Fill") == std::string::npos ? " fill" : ""), def, main, 1);
            p.params.fill = fs;
            p.params.fillAtEnd = true;
            p.params.fillPulses = 4;
            p.controls.fillIntensity = 0.8;
            p.tags.push_back("fill");
        }
        // Odd meters for the genres that live there.
        if (oddMeterGenre(g) && !grooves.empty()) {
            for (TimeSignature ts : {TimeSignature{7, 8}, TimeSignature{5, 4}, TimeSignature{6, 8}}) {
                const auto gs = static_cast<GS>(grooves[0]);
                auto& p = b.add(g, SectionType::Verse, gs, grooveStyleName(gs), def, main, 4, ts);
                p.tags.push_back("odd meter");
            }
        }
        // Shuffle / 12/8 feel for the swung genres.
        if (gw[static_cast<size_t>(GS::Shuffle)] >= 1.0) {
            b.add(g, SectionType::Verse, GS::Shuffle, "Shuffle (slow)", lo + (def - lo) * 0.5, main, 4);
            auto& p = b.add(g, SectionType::Chorus, GS::Shuffle, "Shuffle with ride", def, main, 4);
            p.params.cymbal = CymbalVoice::Ride;
        }
        // Hi-hat technique: foot splashes and offbeat opens on the main hi-hat groove.
        if (!grooves.empty() && (g == Genre::HeavyMetal || g == Genre::Traditional || g == Genre::Groove || g == Genre::NuMetal ||
                                 g == Genre::Progressive || g == Genre::Hardcore)) {
            const auto gs = static_cast<GS>(grooves[0]);
            auto& o = b.add(g, SectionType::Chorus, gs, std::string(grooveStyleName(gs)) + ", open hats", def, main, 4);
            o.params.cymbal = CymbalVoice::HiHatClosed;
            o.params.hatOpening = HatOpening::Offbeats;
            auto& f = b.add(g, SectionType::Bridge, gs, std::string(grooveStyleName(gs)) + ", ride + foot splashes", def, main, 4);
            f.params.cymbal = CymbalVoice::Ride;
            f.params.hatFoot = HatFoot::SplashTwoFour;
            f.params.footing = FootPattern::SingleFoot;
        }
    }
    return b.list;
}

void hitsToJson(Json& o, const std::vector<Hit>& hits) {
    Json a = Json::array();
    for (const auto& h : hits)
        a.push(Json(Json::Array{Json(static_cast<long long>(h.gridTick)), Json(static_cast<long long>(h.tick)), Json(articulationId(h.art)),
                                Json(static_cast<int>(h.velocity)), Json(static_cast<int>(h.baseVelocity)), Json(static_cast<int>(h.limb)),
                                Json(static_cast<int>(h.flags)), Json(h.length)}));
    o["hits"] = a;
}

std::vector<Hit> hitsFromJson(const Json& o) {
    std::vector<Hit> out;
    for (const auto& hj : o["hits"].items()) {
        const auto& a = hj.items();
        if (a.size() < 8) throw JsonError("malformed note in pattern");
        Hit h;
        h.gridTick = static_cast<Tick>(a[0].number());
        h.tick = static_cast<Tick>(a[1].number());
        if (!articulationFromId(a[2].string(), h.art)) continue;
        h.velocity = static_cast<uint8_t>(std::clamp(a[3].integer(100), 1, 127));
        h.baseVelocity = static_cast<uint8_t>(std::clamp(a[4].integer(100), 1, 127));
        h.limb = static_cast<Limb>(std::clamp(a[5].integer(4), 0, 4));
        h.flags = static_cast<uint16_t>(a[6].integer(0));
        h.length = std::max(1, a[7].integer(120));
        out.push_back(h);
    }
    sortHits(out);
    return out;
}

}  // namespace

const std::vector<PatternInfo>& factoryPatterns() {
    static const std::vector<PatternInfo> lib = buildFactory();
    return lib;
}

Song patternSong(const PatternInfo& p, const GenerationSettings& base) {
    GenerationSettings s = base;
    s.genre = p.genre;
    s.bpm = p.bpm;
    s.timeSig = p.timeSig;
    s.skill = p.skill;
    s.seed = p.seed;
    if (!p.user) {
        s.controls = p.controls;
        if (p.params.fill == FillStyle::Auto && !p.params.fillAtEnd) s.controls.fillFrequency = std::min(s.controls.fillFrequency, 0.35);
    }
    Song song = Generator::singlePart(s, p.section, std::max(1, p.bars), p.params);
    song.title = p.name;
    auto& sec = song.sections[0];
    sec.seed = p.seed;
    if (p.user) {
        sec.hits = p.hits;
        sec.generated = true;
        sec.summary = p.technique;
    } else {
        Generator::generateAll(song);
    }
    return song;
}

std::vector<Hit> renderPattern(const PatternInfo& p, const GenerationSettings& base) { return patternSong(p, base).sections[0].hits; }

void insertPattern(Song& song, const PatternInfo& p, size_t at, bool replace) {
    Song ps = patternSong(p, song.settings);
    Section sec = ps.sections[0];
    sec.id = song.nextSectionId++;
    sec.locked = true;
    sec.generated = true;
    sec.summary = "Pattern: " + p.name;
    sec.hasBpm = std::abs(p.bpm - song.settings.bpm) > 1e-6;
    sec.bpm = p.bpm;
    sec.hasTimeSig = p.timeSig.num != song.settings.timeSig.num || p.timeSig.den != song.settings.timeSig.den;
    sec.timeSig = p.timeSig;
    at = std::min(at, song.sections.size());
    if (replace && at < song.sections.size()) song.sections[at] = sec;
    else song.sections.insert(song.sections.begin() + static_cast<std::ptrdiff_t>(at), sec);
    if (at > 0 && !song.sections[at - 1].locked) Generator::generateSection(song, at - 1);
}

PatternInfo patternFromSection(const Song& song, size_t index, const std::string& name, const std::vector<std::string>& tags) {
    PatternInfo p;
    const auto& sec = song.sections.at(index);
    p.user = true;
    p.name = name;
    p.genre = song.settings.genre;
    p.bpm = song.bpmOf(index);
    p.timeSig = song.timeSigOf(index);
    p.skill = song.settings.skill;
    p.section = sec.type;
    p.groove = detail::resolveSectionStyle(song, index).groove;
    p.technique = sec.summary;
    p.tags = tags;
    p.bars = sec.bars;
    p.params = sec.params;
    p.controls = sec.params.hasControls ? sec.params.controls : song.settings.controls;
    p.seed = sec.seed;
    p.hits = sec.hits;
    p.id = "user-" + slug(name) + "-" + std::to_string(hashString(name + std::to_string(sec.hits.size()) + std::to_string(sec.id)) % 1000000);
    return p;
}

Json patternToJson(const PatternInfo& p) {
    Json o = Json::object();
    o["id"] = p.id;
    o["name"] = p.name;
    o["genre"] = genreId(p.genre);
    o["bpm"] = p.bpm;
    o["meter"] = std::to_string(p.timeSig.num) + "/" + std::to_string(p.timeSig.den);
    o["skill"] = static_cast<int>(p.skill);
    o["section"] = sectionTypeId(p.section);
    o["groove"] = grooveStyleId(p.groove);
    o["technique"] = p.technique;
    Json t = Json::array();
    for (const auto& x : p.tags) t.push(Json(x));
    o["tags"] = t;
    o["bars"] = p.bars;
    o["user"] = p.user;
    hitsToJson(o, p.hits);
    return o;
}

PatternInfo patternFromJson(const Json& j) {
    PatternInfo p;
    p.id = j["id"].string();
    p.name = j["name"].string();
    if (p.id.empty() || p.name.empty()) throw JsonError("pattern without id or name");
    if (!genreFromId(j["genre"].string(), p.genre)) p.genre = Genre::Death;
    p.bpm = std::clamp(j["bpm"].number(120), 20.0, 400.0);
    const std::string m = j["meter"].string("4/4");
    const auto slash = m.find('/');
    if (slash != std::string::npos) {
        p.timeSig.num = std::clamp(std::atoi(m.substr(0, slash).c_str()), 1, 32);
        p.timeSig.den = std::clamp(std::atoi(m.substr(slash + 1).c_str()), 1, 32);
    }
    p.skill = static_cast<SkillLevel>(std::clamp(j["skill"].integer(2), 0, 3));
    if (!sectionTypeFromId(j["section"].string(), p.section)) p.section = SectionType::Verse;
    if (!grooveStyleFromId(j["groove"].string(), p.groove)) p.groove = GrooveStyle::StraightBeat;
    p.technique = j["technique"].string();
    for (const auto& t : j["tags"].items()) p.tags.push_back(t.string());
    p.bars = std::clamp(j["bars"].integer(1), 1, 256);
    p.user = j["user"].boolean(true);
    p.hits = hitsFromJson(j);
    return p;
}

Json patternsToJson(const std::vector<PatternInfo>& list) {
    Json o = Json::object();
    o["format"] = "notecomm-patterns";
    o["version"] = 1;
    Json a = Json::array();
    for (const auto& p : list) a.push(patternToJson(p));
    o["patterns"] = a;
    return o;
}

std::vector<PatternInfo> patternsFromJson(const Json& j) {
    if (j["format"].string() != "notecomm-patterns") throw JsonError("not a Note Communication pattern file");
    std::vector<PatternInfo> out;
    for (const auto& p : j["patterns"].items()) out.push_back(patternFromJson(p));
    return out;
}

std::vector<size_t> searchPatterns(const std::vector<PatternInfo>& all, const PatternQuery& q) {
    std::vector<std::string> words;
    {
        std::string w;
        for (char ch : lower(q.text) + " ") {
            if (std::isspace(static_cast<unsigned char>(ch))) { if (!w.empty()) words.push_back(w); w.clear(); }
            else w += ch;
        }
    }
    std::vector<size_t> out;
    for (size_t i = 0; i < all.size(); ++i) {
        const auto& p = all[i];
        if (q.genre >= 0 && static_cast<int>(p.genre) != q.genre) continue;
        if (q.section >= 0 && static_cast<int>(p.section) != q.section) continue;
        if (q.groove >= 0 && static_cast<int>(p.groove) != q.groove) continue;
        if (q.skill >= 0 && static_cast<int>(p.skill) != q.skill) continue;
        if (q.meterNum > 0 && (p.timeSig.num != q.meterNum || p.timeSig.den != q.meterDen)) continue;
        if (p.bpm < q.bpmMin || p.bpm > q.bpmMax) continue;
        if (q.source == PatternQuery::Source::Factory && p.user) continue;
        if (q.source == PatternQuery::Source::User && !p.user) continue;
        if (q.favoritesOnly && !q.favorites.count(p.id)) continue;
        if (!words.empty()) {
            std::string hay = lower(p.name + " " + genreName(p.genre) + " " + sectionTypeName(p.section) + " " + grooveStyleName(p.groove) + " " +
                                    p.technique + " " + skillName(p.skill) + " " + std::to_string(static_cast<int>(p.bpm)) + " " +
                                    std::to_string(p.timeSig.num) + "/" + std::to_string(p.timeSig.den) + (p.user ? " user mine" : " factory"));
            for (const auto& t : p.tags) hay += " " + lower(t);
            bool all_ = true;
            for (const auto& w : words) if (hay.find(w) == std::string::npos) { all_ = false; break; }
            if (!all_) continue;
        }
        out.push_back(i);
    }
    return out;
}

}  // namespace nc
