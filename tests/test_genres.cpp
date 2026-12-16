// The genres added in 1.2 (Sludge, Nu Metal, Symphonic, Speed, Traditional, Modern) and the two
// grooves they introduced (Shuffle, Bounce): each must sound like itself, not like another genre
// at a different tempo.
#include <cmath>
#include <map>

#include "TestHelpers.h"
#include "Patterns.h"
#include "notecomm/Genre.h"

using namespace nc;
using th::validateSection;

namespace {

// Groove usage over several full songs of a genre at its default tempo.
std::map<GrooveStyle, double> grooveUse(Genre g, int songs = 8) {
    std::map<GrooveStyle, double> use;
    double total = 0;
    for (int i = 0; i < songs; ++i) {
        GenerationSettings s;
        s.genre = g;
        s.bpm = genreProfile(g).bpmDefault;
        s.seed = 1000 + static_cast<uint64_t>(i) * 7;
        Song song = Generator::autoArrange(s, 200);
        Generator::generateAll(song);
        for (size_t k = 0; k < song.sections.size(); ++k) {
            validateSection(song, k);
            if (song.sections[k].type == SectionType::Ending) continue;
            const auto st = detail::resolveSectionStyle(song, k);
            use[st.groove] += song.sections[k].bars;
            total += song.sections[k].bars;
        }
    }
    for (auto& [k, v] : use) v /= total;
    return use;
}

double share(const std::map<GrooveStyle, double>& m, std::initializer_list<GrooveStyle> gs) {
    double s = 0;
    for (auto g : gs) { auto it = m.find(g); if (it != m.end()) s += it->second; }
    return s;
}

// Distance between two genres' groove vocabularies (0 = identical, 2 = nothing in common).
double distance(const std::map<GrooveStyle, double>& a, const std::map<GrooveStyle, double>& b) {
    double d = 0;
    for (int i = 0; i < kGrooveStyleCount; ++i) {
        const auto g = static_cast<GrooveStyle>(i);
        const double x = a.count(g) ? a.at(g) : 0, y = b.count(g) ? b.at(g) : 0;
        d += std::fabs(x - y);
    }
    return d;
}

Song part(Genre g, double bpm, GrooveStyle groove, uint64_t seed = 3) {
    GenerationSettings s;
    s.genre = g;
    s.bpm = bpm;
    s.seed = seed;
    s.humanize.amount = 0;
    s.controls.fillFrequency = 0;  // no phrase fills: test the groove itself
    SectionParams p;
    p.groove = groove;
    p.fillAtEnd = false;
    p.crashOnEntry = false;
    Song song = Generator::singlePart(s, SectionType::Verse, 4, p);
    Generator::generateAll(song);
    validateSection(song, 0);
    return song;
}

}  // namespace

TEST("genres: names, ids and tempo ranges of the six new genres") {
    const std::pair<Genre, const char*> want[] = {{Genre::Sludge, "Sludge Metal"}, {Genre::NuMetal, "Nu Metal"},
                                                  {Genre::Symphonic, "Symphonic Metal"}, {Genre::Speed, "Speed Metal"},
                                                  {Genre::Traditional, "Traditional Metal"}, {Genre::Modern, "Modern Metal"}};
    for (auto [g, name] : want) {
        CHECK(std::string(genreName(g)) == name);
        Genre back;
        CHECK(genreFromId(genreId(g), back) && back == g);
        const auto& p = genreProfile(g);
        CHECK(p.genre == g);
        CHECK(p.bpmMin < p.bpmDefault && p.bpmDefault < p.bpmMax);
    }
    CHECK(genreProfile(Genre::Sludge).bpmDefault < 90);
    CHECK(genreProfile(Genre::Speed).bpmDefault >= 200);
    CHECK(kGenreCount == 22);
}

TEST("shuffle groove: triplet-feel cymbal, backbeat (half-time when slow), swung pickups") {
    Song fast = part(Genre::Traditional, 130, GrooveStyle::Shuffle);
    const Tick third = kPPQ / 3;
    int cym = 0;
    for (const auto& h : fast.sections[0].hits) {
        if (h.limb == Limb::RightHand && isCymbal(h.art)) {
            ++cym;
            const Tick inBeat = h.gridTick % kPPQ;
            CHECK_MSG(inBeat == 0 || inBeat == 2 * third, "cymbal off the triplet grid at " << h.gridTick);
        }
        if (h.art == Articulation::Kick) CHECK(h.gridTick % kPPQ == 0 || h.gridTick % kPPQ == 2 * third);
    }
    CHECK(cym == 4 * 4 * 2);
    int backbeats = 0;
    for (const auto& h : fast.sections[0].hits) if (h.has(kFlagBackbeat)) { ++backbeats; CHECK(h.gridTick % (4 * kPPQ) == kPPQ || h.gridTick % (4 * kPPQ) == 3 * kPPQ); }
    CHECK(backbeats == 8);
    Song slow = part(Genre::Sludge, 75, GrooveStyle::Shuffle);
    backbeats = 0;
    for (const auto& h : slow.sections[0].hits) if (h.has(kFlagBackbeat)) { ++backbeats; CHECK(h.gridTick % (4 * kPPQ) == 2 * kPPQ); }
    CHECK(backbeats == 4);  // half-time shuffle: snare on 3
}

TEST("bounce groove: 16th hats, syncopated kicks off the beat, fat backbeat") {
    Song song = part(Genre::NuMetal, 100, GrooveStyle::Bounce);
    int hats = 0, offbeatKicks = 0, kicks = 0, backbeats = 0;
    for (const auto& h : song.sections[0].hits) {
        if (h.limb == Limb::RightHand && (h.art == Articulation::HiHatClosed || h.art == Articulation::HiHatTight || h.art == Articulation::HiHatOpen)) ++hats;
        if (h.art == Articulation::Kick) { ++kicks; offbeatKicks += h.gridTick % kEighth != 0; }
        if (h.has(kFlagBackbeat)) ++backbeats;
    }
    CHECK_MSG(hats >= 4 * 16 - 2, "hats " << hats);
    CHECK(backbeats == 8);
    CHECK_MSG(kicks >= 4 * 4 && offbeatKicks >= 4, "kicks " << kicks << ", on 16th e/a " << offbeatKicks);
}

TEST("genres: each new genre plays its own vocabulary") {
    const auto sludge = grooveUse(Genre::Sludge), nu = grooveUse(Genre::NuMetal), symph = grooveUse(Genre::Symphonic),
               speed = grooveUse(Genre::Speed), trad = grooveUse(Genre::Traditional), modern = grooveUse(Genre::Modern);
    using GS = GrooveStyle;
    // Sludge: slow, heavy, swung: shuffle, half-time, doom and breakdowns, almost no fast parts.
    CHECK_MSG(share(sludge, {GS::Shuffle, GS::HalfTime, GS::Doom, GS::Breakdown}) > 0.6, "sludge heavy share");
    CHECK(share(sludge, {GS::Shuffle}) > 0.12);
    CHECK(share(sludge, {GS::Blast, GS::DoubleTime, GS::ThrashSkank}) < 0.05);
    // Nu metal: the bounce dominates, never blasts.
    CHECK_MSG(share(nu, {GS::Bounce}) > 0.3, "nu bounce share " << share(nu, {GS::Bounce}));
    CHECK(share(nu, {GS::Blast}) == 0.0);
    // Symphonic: driving double bass and gallops, toms; few blasts.
    CHECK(share(symph, {GS::DoubleBass, GS::Gallop}) > 0.3);
    CHECK(share(symph, {GS::Blast}) < 0.1);
    // Speed: fast skank and double-time drive.
    CHECK(share(speed, {GS::ThrashSkank, GS::DoubleTime}) > 0.35);
    // Traditional: straight beats and gallops, some shuffle, no blasts, no breakdowns.
    CHECK(share(trad, {GS::StraightBeat, GS::Gallop}) > 0.4);
    CHECK(share(trad, {GS::Blast, GS::Breakdown, GS::Djent}) == 0.0);
    // Modern: half-time, double bass, breakdowns and djent syncopation.
    CHECK(share(modern, {GS::HalfTime, GS::Breakdown, GS::Djent, GS::Polyrhythm}) > 0.35);

    // None of them is another genre at a different tempo: every pair of the 22 genres differs.
    std::vector<std::map<GrooveStyle, double>> all;
    for (int g = 0; g < kGenreCount; ++g) all.push_back(grooveUse(static_cast<Genre>(g), 4));
    for (int a = 0; a < kGenreCount; ++a)
        for (int b = a + 1; b < kGenreCount; ++b) {
            if (a < static_cast<int>(Genre::Sludge) && b < static_cast<int>(Genre::Sludge)) continue;  // only pairs with a new genre
            CHECK_MSG(distance(all[static_cast<size_t>(a)], all[static_cast<size_t>(b)]) > 0.3,
                      genreName(static_cast<Genre>(a)) << " vs " << genreName(static_cast<Genre>(b)) << ": "
                                                       << distance(all[static_cast<size_t>(a)], all[static_cast<size_t>(b)]));
        }
}
