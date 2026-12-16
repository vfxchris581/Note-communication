// Per-drum control: hit runs, triple and single kicks, foot patterns, hi-hat opening and foot
// patterns, choked stabs and rhythmic density.
#include <cmath>
#include <map>

#include "TestHelpers.h"
#include "notecomm/Editing.h"
#include "notecomm/Genre.h"
#include "notecomm/Performance.h"
#include "notecomm/Project.h"

using namespace nc;
using namespace th;

namespace {

GenerationSettings base(double bpm = 160) {
    GenerationSettings s;
    s.genre = Genre::Death;
    s.bpm = bpm;
    s.seed = 31;
    s.humanize.amount = 0;  // test the written part
    return s;
}

Song part(const GenerationSettings& s, SectionParams p, SectionType t = SectionType::Verse, int bars = 8) {
    Song song = Generator::singlePart(s, t, bars, p);
    Generator::generateAll(song);
    return song;
}

std::vector<Hit> of(const Song& song, Articulation a) {
    std::vector<Hit> v;
    for (const auto& h : song.sections[0].hits) if (h.art == a) v.push_back(h);
    return v;
}

SectionParams doubleBass(KickPattern k = KickPattern::Straight16) {
    SectionParams p;
    p.groove = GrooveStyle::DoubleBass;
    p.kick = k;
    p.cymbal = CymbalVoice::Ride;
    p.fillAtEnd = false;
    p.crashOnEntry = false;
    return p;
}

}  // namespace

TEST("hit run: three kicks are three user notes, alternating feet") {
    std::vector<Hit> hits;
    edit::HitRun r;
    r.art = Articulation::Kick;
    r.count = 3;
    r.start = kPPQ;
    r.spacing = kSixteenth;
    r.velocity = 100;
    auto sel = edit::addRun(hits, r, 8 * kPPQ);
    CHECK(sel.size() == 3 && hits.size() == 3);
    for (size_t i = 0; i < hits.size(); ++i) {
        CHECK(hits[i].art == Articulation::Kick);
        CHECK(hits[i].gridTick == kPPQ + static_cast<Tick>(i) * kSixteenth && hits[i].tick == hits[i].gridTick);
        CHECK(hits[i].velocity == 100);
        CHECK(hits[i].flags & kFlagUser);
    }
    CHECK(hits[0].limb == Limb::RightFoot && hits[1].limb == Limb::LeftFoot && hits[2].limb == Limb::RightFoot);
    // One foot only.
    r.feet = edit::HitRun::Feet::LeftOnly;
    edit::addRun(hits, r, 8 * kPPQ);
    CHECK(hits.size() == 3);  // replaced, not duplicated
    for (const auto& h : hits) CHECK(h.limb == Limb::LeftFoot);
}

TEST("hit run: accents, crescendo, replace range, clipped at the section end") {
    std::vector<Hit> hits;
    for (int i = 0; i < 16; ++i) {
        Hit h;
        h.tick = h.gridTick = i * kSixteenth;
        h.art = Articulation::SnareCenter;
        h.velocity = h.baseVelocity = 90;
        hits.push_back(h);
    }
    edit::HitRun r;
    r.art = Articulation::SnareCenter;
    r.count = 8;
    r.start = 4 * kSixteenth;
    r.spacing = kSixteenth / 2;  // 32nds
    r.velocity = 70;
    r.crescendo = 40;
    r.accentEvery = 4;
    edit::addRun(hits, r, 4 * kPPQ);
    std::vector<Hit> run;
    for (const auto& h : hits) if (h.flags & kFlagUser) run.push_back(h);
    CHECK(run.size() == 8);
    CHECK(run.front().velocity == 70 + 14 && run.back().velocity == 110);  // accent on 1st, crescendo to +40
    CHECK(run[4].has(kFlagAccent) && !run[1].has(kFlagAccent));
    CHECK(run[0].limb == Limb::RightHand && run[1].limb == Limb::LeftHand);
    // The old snare notes inside the run's span are gone, the ones outside stay.
    int old = 0;
    for (const auto& h : hits) if (!(h.flags & kFlagUser)) { ++old; CHECK(h.gridTick < 4 * kSixteenth || h.gridTick >= 8 * kSixteenth); }
    CHECK(old == 12);
    // Clipped at the end.
    std::vector<Hit> h2;
    r.start = 4 * kPPQ - kSixteenth;
    r.replace = false;
    CHECK(edit::addRun(h2, r, 4 * kPPQ).size() == 2);
}

TEST("triple kicks: lead-other-lead 16th-triplet bursts on every pulse") {
    auto s = base(150);
    Song song = part(s, doubleBass(KickPattern::Triples));
    const auto kicks = of(song, Articulation::Kick);
    CHECK(!kicks.empty());
    std::map<Tick, std::vector<Hit>> byBeat;
    for (const auto& k : kicks) byBeat[k.gridTick / kPPQ].push_back(k);
    int triples = 0;
    for (auto& [beat, v] : byBeat) {
        if (v.size() != 3) continue;
        ++triples;
        CHECK(v[0].gridTick % kPPQ == 0 && v[1].gridTick - v[0].gridTick == kPPQ / 6 && v[2].gridTick - v[1].gridTick == kPPQ / 6);
        CHECK(v[0].limb == v[2].limb && v[0].limb != v[1].limb);
    }
    CHECK_MSG(triples >= 24, "triples found " << triples);
    validateSection(song, 0);
    CHECK(std::string(kickPatternName(KickPattern::Triples)) == "Triple-Kick Bursts");
}

TEST("single kick: one foot, never faster than one foot can play") {
    for (double bpm : {100.0, 180.0, 240.0}) {
        auto s = base(bpm);
        Song song = part(s, doubleBass(KickPattern::SingleKick));
        const auto kicks = of(song, Articulation::Kick);
        CHECK(!kicks.empty());
        const Tick gap = secondsToTicks(1.0 / limitsFor(s.skill).footPerSec, bpm);
        for (size_t i = 0; i < kicks.size(); ++i) {
            CHECK(kicks[i].limb == Limb::RightFoot);
            if (i) CHECK(kicks[i].gridTick - kicks[i - 1].gridTick >= gap);
        }
        validateSection(song, 0);
    }
}

TEST("foot patterns: alternate, lead on beats, doubles, single foot") {
    auto s = base(140);
    auto feetOf = [](const Song& song) {
        std::vector<Hit> v;
        for (const auto& h : song.sections[0].hits) if (h.art == Articulation::Kick) v.push_back(h);
        return v;
    };
    // Alternate: strict R L R L.
    auto p = doubleBass();
    p.footing = FootPattern::Alternate;
    Song a = part(s, p);
    auto k = feetOf(a);
    for (size_t i = 1; i < k.size(); ++i) CHECK(k[i].limb != k[i - 1].limb);
    validateSection(a, 0);
    // Lead on beats: every kick on a beat is the lead foot.
    p.footing = FootPattern::LeadOnBeats;
    s.leadRightFoot = false;
    Song lb = part(s, p);
    for (const auto& h : feetOf(lb)) if (h.gridTick % kPPQ == 0) CHECK(h.limb == Limb::LeftFoot);
    validateSection(lb, 0);
    s.leadRightFoot = true;
    // Doubles at a tempo where pairs are playable: R R L L.
    p.footing = FootPattern::Doubles;
    p.kick = KickPattern::Alternating8;
    Song d = part(base(120), p);
    k = feetOf(d);
    CHECK(k.size() >= 8);
    int pairs = 0;
    for (size_t i = 0; i + 1 < k.size(); i += 2) if (k[i].limb == k[i + 1].limb) ++pairs;
    CHECK_MSG(pairs * 2 >= static_cast<int>(k.size()) - 2, "doubles " << pairs << " of " << k.size());
    validateSection(d, 0);
    // Doubles too fast for pairs fall back to alternating, still playable.
    p.kick = KickPattern::Straight32;
    Song fast = part(base(200), p);
    validateSection(fast, 0);
    // Single foot: all right foot, thinned to what one foot can play.
    p.footing = FootPattern::SingleFoot;
    p.kick = KickPattern::Straight16;
    Song sf = part(base(200), p);
    k = feetOf(sf);
    const Tick gap = secondsToTicks(1.0 / limitsFor(s.skill).footPerSec, 200);
    for (size_t i = 0; i < k.size(); ++i) {
        CHECK(k[i].limb == Limb::RightFoot);
        if (i) CHECK(k[i].gridTick - k[i - 1].gridTick >= gap);
    }
    validateSection(sf, 0);
    CHECK(sf.sections[0].summary.find("Single Foot") != std::string::npos);
}

TEST("hi-hat opening patterns") {
    auto s = base(120);
    s.genre = Genre::HeavyMetal;
    SectionParams p;
    p.groove = GrooveStyle::StraightBeat;
    p.cymbal = CymbalVoice::HiHatClosed;
    p.cymbalRate = 2;
    p.fillAtEnd = false;
    p.crashOnEntry = false;
    auto hats = [](const Song& song) {
        std::vector<Hit> v;
        for (const auto& h : song.sections[0].hits)
            if ((h.art == Articulation::HiHatClosed || h.art == Articulation::HiHatOpen || h.art == Articulation::HiHatTight) && h.limb != Limb::LeftFoot)
                v.push_back(h);
        return v;
    };
    p.hatOpening = HatOpening::Offbeats;
    Song off = part(s, p);
    int opens = 0;
    for (const auto& h : hats(off)) {
        CHECK((h.art == Articulation::HiHatOpen) == (h.gridTick % kPPQ == kEighth));
        opens += h.art == Articulation::HiHatOpen;
    }
    CHECK(opens >= 20);
    validateSection(off, 0);

    p.hatOpening = HatOpening::None;
    for (const auto& h : hats(part(s, p))) CHECK(h.art != Articulation::HiHatOpen);

    p.hatOpening = HatOpening::BarEnd;
    Song be = part(s, p);
    const Tick bar = be.timeSigOf(0).ticksPerBar();
    int barEnds = 0;
    for (const auto& h : hats(be)) {
        CHECK((h.art == Articulation::HiHatOpen) == (h.gridTick % bar == bar - kEighth));
        barEnds += h.art == Articulation::HiHatOpen;
    }
    CHECK(barEnds >= 7);  // the last bar ends on a snare figure in this groove
}

TEST("hi-hat foot: pedal on beats under the ride, foot splashes on 2 and 4") {
    auto s = base(120);
    s.genre = Genre::HeavyMetal;
    s.kit.doublePedal = false;  // left foot free for the hi-hat
    SectionParams p;
    p.groove = GrooveStyle::StraightBeat;
    p.cymbal = CymbalVoice::Ride;
    p.fillAtEnd = false;
    p.hatFoot = HatFoot::Quarters;
    Song q = part(s, p);
    const auto pedals = of(q, Articulation::HiHatPedal);
    CHECK(pedals.size() == 32);  // 8 bars x 4 beats
    for (const auto& h : pedals) CHECK(h.gridTick % kPPQ == 0 && h.limb == Limb::LeftFoot);
    validateSection(q, 0);

    p.hatFoot = HatFoot::SplashTwoFour;
    Song sp = part(s, p);
    const auto splashes = of(sp, Articulation::HiHatPedalSplash);
    CHECK(splashes.size() >= 12);
    for (const auto& h : splashes) CHECK(h.gridTick % kPPQ == 0 && (h.gridTick / kPPQ) % 2 == 1);
    CHECK(of(sp, Articulation::HiHatPedal).empty());
    validateSection(sp, 0);

    p.hatFoot = HatFoot::None;
    Song none = part(s, p);
    CHECK(of(none, Articulation::HiHatPedal).empty() && of(none, Articulation::HiHatPedalSplash).empty());

    // With double bass the left foot is on the kick: no pedal under left-foot kicks.
    auto s2 = base(140);
    auto db = doubleBass();
    db.hatFoot = HatFoot::Quarters;
    db.footing = FootPattern::Alternate;
    Song dbSong = part(s2, db);
    for (const auto& ped : of(dbSong, Articulation::HiHatPedal))
        for (const auto& k : of(dbSong, Articulation::Kick))
            if (k.limb == Limb::LeftFoot) CHECK(std::abs(static_cast<double>(k.gridTick - ped.gridTick)) >= kSixteenth);
    validateSection(dbSong, 0);
}

TEST("cymbal chokes: accented crash stabs followed by a rest are choked an 8th later") {
    int chokes = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        auto s = base(110);
        s.genre = Genre::Deathcore;
        s.seed = seed;
        SectionParams p;
        p.groove = GrooveStyle::Breakdown;
        p.chokes = true;
        Song song = part(s, p, SectionType::Breakdown, 8);
        const auto& hits = song.sections[0].hits;
        for (const auto& c : hits) {
            if (c.art != Articulation::Crash1Choke && c.art != Articulation::Crash2Choke) continue;
            ++chokes;
            const Articulation crash = c.art == Articulation::Crash1Choke ? Articulation::Crash1 : Articulation::Crash2;
            bool struck = false;
            for (const auto& h : hits) struck |= h.art == crash && h.gridTick == c.gridTick - kEighth && h.has(kFlagAccent);
            CHECK(struck);
        }
        validateSection(song, 0);
        p.chokes = false;
        Song off = part(s, p, SectionType::Breakdown, 8);
        for (const auto& h : off.sections[0].hits) CHECK(h.art != Articulation::Crash1Choke && h.art != Articulation::Crash2Choke);
    }
    CHECK_MSG(chokes >= 3, "chokes " << chokes);
}

TEST("rhythmic density: more riff-locked kicks and ghosts at high density") {
    double lo = 0, hi = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        for (double d : {0.0, 1.0}) {
            auto s = base(170);
            s.genre = Genre::Groove;
            s.seed = seed;
            s.controls.density = d;
            SectionParams p;
            p.groove = GrooveStyle::Djent;
            p.fillAtEnd = false;
            Song song = part(s, p);
            const double n = static_cast<double>(of(song, Articulation::Kick).size() + of(song, Articulation::SnareGhost).size());
            (d < 0.5 ? lo : hi) += n;
            validateSection(song, 0);
        }
    }
    CHECK_MSG(hi > lo * 1.15, "density 1: " << hi << " vs density 0: " << lo);
}

TEST("per-drum section settings survive a save") {
    Song song = part(base(), doubleBass(KickPattern::Triples));
    auto& p = song.sections[0].params;
    p.footing = FootPattern::Doubles;
    p.hatOpening = HatOpening::TwoBarEnd;
    p.hatFoot = HatFoot::SplashOffbeats;
    p.chokes = true;
    song.settings.controls.density = 0.83;
    Song back = songFromJson(songToJson(song));
    const auto& b = back.sections[0].params;
    CHECK(b.kick == KickPattern::Triples && b.footing == FootPattern::Doubles && b.hatOpening == HatOpening::TwoBarEnd &&
          b.hatFoot == HatFoot::SplashOffbeats && b.chokes);
    CHECK(std::fabs(back.settings.controls.density - 0.83) < 1e-9);
    for (int i = 0; i < kFootPatternCount; ++i) { FootPattern f; CHECK(footPatternFromId(footPatternId(static_cast<FootPattern>(i)), f) && static_cast<int>(f) == i); }
    for (int i = 0; i < kHatOpeningCount; ++i) { HatOpening f; CHECK(hatOpeningFromId(hatOpeningId(static_cast<HatOpening>(i)), f) && static_cast<int>(f) == i); }
    for (int i = 0; i < kHatFootCount; ++i) { HatFoot f; CHECK(hatFootFromId(hatFootId(static_cast<HatFoot>(i)), f) && static_cast<int>(f) == i); }
}

TEST("editor swing: off-beat grid notes move later; 50 % is straight, 67 % a triplet feel") {
    std::vector<Hit> hits;
    for (int i = 0; i < 8; ++i) {
        Hit h;
        h.tick = h.gridTick = i * kEighth;
        h.art = Articulation::HiHatClosed;
        h.velocity = h.baseVelocity = 90;
        hits.push_back(h);
    }
    std::vector<size_t> all;
    for (size_t i = 0; i < hits.size(); ++i) all.push_back(i);
    auto straight = hits;
    edit::swing(straight, all, kEighth, 50);
    for (size_t i = 0; i < hits.size(); ++i) CHECK(straight[i].tick == hits[i].tick);
    auto trip = hits;
    edit::swing(trip, all, kEighth, 66.6667);
    for (const auto& h : trip) {
        const Tick inBeat = h.gridTick % kPPQ;
        CHECK_MSG(inBeat == 0 || inBeat == 2 * kPPQ / 3, "swung to " << inBeat);
        CHECK(h.tick == h.gridTick);
    }
    auto dotted = hits;
    edit::swing(dotted, all, kEighth, 75);
    for (const auto& h : dotted) CHECK(h.gridTick % kPPQ == 0 || h.gridTick % kPPQ == 3 * kPPQ / 4);
    // Only the selected notes move.
    auto part = hits;
    edit::swing(part, {1}, kEighth, 66.6667);
    int moved = 0;
    for (const auto& h : part) moved += h.gridTick % kEighth != 0;
    CHECK(moved == 1);
}
