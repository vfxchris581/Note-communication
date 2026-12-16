// Humanization profiles and the individual humanization controls.
// Each control is tested for the musical effect it promises, measured on a fixed groove.
#include <cmath>

#include "TestHelpers.h"
#include "notecomm/Genre.h"
#include "notecomm/Performance.h"
#include "notecomm/Humanizer.h"
#include "notecomm/Project.h"

using namespace nc;
using namespace th;

namespace {

Hit hit(Tick t, Articulation a, Limb l, uint16_t flags, int vel) {
    Hit h;
    h.tick = h.gridTick = t;
    h.art = a;
    h.limb = l;
    h.flags = flags;
    h.velocity = h.baseVelocity = static_cast<uint8_t>(vel);
    return h;
}

// 8 bars of a metal groove at 16ths: alternating double bass, 8th hats with 16th fills of the
// gaps, backbeat snare, ghost notes, a crash on every bar, a flam on each bar's last beat and a
// one-beat snare/tom fill at the end of every other bar.
std::vector<Hit> groove() {
    std::vector<Hit> v;
    const Tick bar = 4 * kPPQ;
    for (int b = 0; b < 8; ++b) {
        const Tick t0 = b * bar;
        const bool fillBar = b % 2 == 1;
        for (int i = 0; i < 16; ++i) {
            const Tick t = t0 + i * kSixteenth;
            v.push_back(hit(t, Articulation::Kick, i % 2 ? Limb::LeftFoot : Limb::RightFoot, 0, 104));
            if (fillBar && i >= 12) {
                const Articulation a = i < 14 ? Articulation::SnareCenter : Articulation::Tom2;
                v.push_back(hit(t, a, i % 2 ? Limb::LeftHand : Limb::RightHand, kFlagFill, 96));
                continue;
            }
            if (i == 0) v.push_back(hit(t, Articulation::Crash1, Limb::RightHand, kFlagDownbeat, 112));
            else v.push_back(hit(t, Articulation::HiHatClosed, Limb::RightHand, (i % 4 == 0) ? kFlagAccent : 0, 92));
            if (i == 4 || i == 12) v.push_back(hit(t, Articulation::SnareCenter, Limb::LeftHand, kFlagBackbeat, 118));
            else if (i == 7 || i == 10) v.push_back(hit(t, Articulation::SnareGhost, Limb::LeftHand, kFlagGhost, 38));
        }
        if (!fillBar) {
            const Tick t = t0 + 14 * kSixteenth;
            v.push_back(hit(t, Articulation::SnareCenter, Limb::LeftHand, kFlagAccent, 110));
            v.push_back(hit(t, Articulation::SnareCenter, Limb::RightHand, kFlagGrace, 60));
        }
    }
    sortHits(v);
    return v;
}

HumanizeContext context(HumanizeProfile p, double amount = 1.0) {
    HumanizeContext c;
    applyHumanizeProfile(p, c.settings);
    c.settings.amount = amount;
    c.bpm = 160;
    c.kickConsistency = 0.7;
    c.feel.snareMs = 6;
    c.feel.cymbalMs = -3;
    c.seed = 77;
    return c;
}

std::vector<Hit> run(const HumanizeContext& c) {
    auto h = groove();
    Humanizer(c).apply(h);
    return h;
}

template <class Pred>
double meanVel(const std::vector<Hit>& h, Pred p) {
    double s = 0;
    int n = 0;
    for (const auto& x : h)
        if (p(x)) { s += x.velocity; ++n; }
    return n ? s / n : 0;
}
template <class Pred>
double sdVel(const std::vector<Hit>& h, Pred p) {
    const double m = meanVel(h, p);
    double s = 0;
    int n = 0;
    for (const auto& x : h)
        if (p(x)) { s += (x.velocity - m) * (x.velocity - m); ++n; }
    return n > 1 ? std::sqrt(s / (n - 1)) : 0;
}
double meanAbsOffsetMs(const std::vector<Hit>& h, double bpm) {
    double s = 0;
    for (const auto& x : h) s += std::fabs(ticksToSeconds(x.tick - x.gridTick, bpm)) * 1000.0;
    return s / static_cast<double>(h.size());
}
bool isKick(const Hit& h) { return h.art == Articulation::Kick; }
bool isBackbeat(const Hit& h) { return h.has(kFlagBackbeat); }

// Runs `c` with one control set low and high and returns {low result, high result}.
template <class F>
std::pair<std::vector<Hit>, std::vector<Hit>> sweep(HumanizeContext c, double HumanizeSettings::*field, F) {
    c.settings.*field = 0.0;
    auto lo = run(c);
    c.settings.*field = 1.0;
    auto hi = run(c);
    return {lo, hi};
}

}  // namespace

TEST("humanize profiles: ids, names, apply and match back; edits become Custom") {
    for (int i = 0; i < kHumanizeProfileCount; ++i) {
        const auto p = static_cast<HumanizeProfile>(i);
        HumanizeProfile back;
        CHECK(humanizeProfileFromId(humanizeProfileId(p), back));
        CHECK(back == p);
        CHECK(std::string(humanizeProfileName(p)).size() > 3);
        CHECK(std::string(humanizeProfileDescription(p)).size() > 10);
        if (p == HumanizeProfile::Custom) continue;
        HumanizeSettings s;
        s.amount = 0.33;
        applyHumanizeProfile(p, s);
        CHECK(s.profile == p);
        CHECK(std::fabs(s.amount - 0.33) < 1e-9);  // a profile never changes the amount
        CHECK(matchHumanizeProfile(s) == p);
        s.flamWidth = std::fmod(s.flamWidth + 0.21, 1.0);
        CHECK(matchHumanizeProfile(s) == HumanizeProfile::Custom);
    }
    HumanizeSettings def;
    CHECK(matchHumanizeProfile(def) == def.profile);  // defaults are a real profile
    // Required profile names.
    const char* want[] = {"Tight Studio Drummer", "Technical Metal Drummer", "Aggressive Metal Drummer",
                          "Natural Live Drummer", "Machine-Tight Metal", "Loose Human Performance"};
    for (const char* w : want) {
        bool found = false;
        for (int i = 0; i < kHumanizeProfileCount; ++i) found |= std::string(humanizeProfileName(static_cast<HumanizeProfile>(i))) == w;
        CHECK_MSG(found, "missing profile " << w);
    }
}

TEST("humanize: amount 0 % is the programmed part for every profile; deterministic otherwise") {
    const auto ref = run(context(HumanizeProfile::TightStudio, 0.0));
    for (int i = 1; i < kHumanizeProfileCount; ++i) {
        const auto h = run(context(static_cast<HumanizeProfile>(i), 0.0));
        for (size_t k = 0; k < h.size(); ++k) {
            if (h[k].has(kFlagGrace)) continue;
            CHECK(h[k].tick == h[k].gridTick);
            CHECK(h[k].velocity == ref[k].velocity);
        }
        const auto a = run(context(static_cast<HumanizeProfile>(i), 1.0));
        const auto b = run(context(static_cast<HumanizeProfile>(i), 1.0));
        for (size_t k = 0; k < a.size(); ++k) { CHECK(a[k].tick == b[k].tick); CHECK(a[k].velocity == b[k].velocity); }
    }
}

TEST("humanize: amount scales the performance from 0 % to 100 %") {
    double prev = -1;
    for (double amt : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        const double off = meanAbsOffsetMs(run(context(HumanizeProfile::NaturalLive, amt)), 160);
        CHECK_MSG(off >= prev - 0.05, "offset not growing with amount at " << amt);
        prev = off;
    }
    CHECK(prev > 1.0);
}

TEST("humanize profiles: machine-tight < technical < tight studio < natural live < loose in timing and dynamics") {
    const HumanizeProfile order[] = {HumanizeProfile::MachineTight, HumanizeProfile::TechnicalMetal, HumanizeProfile::TightStudio,
                                     HumanizeProfile::NaturalLive, HumanizeProfile::LooseHuman};
    double lastOff = -1, lastKick = -1;
    for (auto p : order) {
        const auto h = run(context(p));
        const double off = meanAbsOffsetMs(h, 160);
        const double kick = sdVel(h, isKick);
        CHECK_MSG(off > lastOff, humanizeProfileName(p) << " timing " << off << " vs " << lastOff);
        CHECK_MSG(kick >= lastKick - 0.25, humanizeProfileName(p) << " kick spread " << kick << " vs " << lastKick);
        lastOff = off;
        lastKick = kick;
    }
    const auto machine = run(context(HumanizeProfile::MachineTight));
    CHECK(meanAbsOffsetMs(machine, 160) < 1.0);   // effectively on the grid
    CHECK(sdVel(machine, isKick) < 1.5);          // identical kicks
    // Aggressive hits hardest.
    const double agg = meanVel(run(context(HumanizeProfile::AggressiveMetal)), [](const Hit& x) { return !x.has(kFlagGhost); });
    for (auto p : order)
        CHECK(agg > meanVel(run(context(p)), [](const Hit& x) { return !x.has(kFlagGhost); }));
}

TEST("humanize controls: kick and snare consistency flatten their dynamics") {
    auto c = context(HumanizeProfile::NaturalLive);
    auto k = sweep(c, &HumanizeSettings::kickConsistency, 0);
    CHECK(sdVel(k.first, isKick) > 2.0 * sdVel(k.second, isKick));
    auto s = sweep(c, &HumanizeSettings::snareConsistency, 0);
    CHECK(sdVel(s.first, isBackbeat) > 1.5 * sdVel(s.second, isBackbeat));
}

TEST("humanize controls: accents, ghost dynamics, hi-hat articulation, cymbal accents") {
    auto c = context(HumanizeProfile::TightStudio);
    c.settings.velocityVariation = 0;  // isolate the shaping
    auto contrast = [](const std::vector<Hit>& h) {
        return meanVel(h, isBackbeat) - meanVel(h, [](const Hit& x) {
                   return x.art == Articulation::SnareCenter && !x.has(kFlagBackbeat) && !x.has(kFlagGrace) && !x.has(kFlagAccent);
               });
    };
    auto a = sweep(c, &HumanizeSettings::accentStrength, 0);
    CHECK(contrast(a.second) > contrast(a.first) + 8);

    auto ghost = [](const Hit& x) { return x.has(kFlagGhost); };
    auto g = sweep(c, &HumanizeSettings::ghostDynamics, 0);
    CHECK(meanVel(g.second, ghost) > meanVel(g.first, ghost) + 6);
    for (const auto& x : g.second) if (ghost(x)) CHECK(x.velocity < 60);

    auto hatShape = [](const std::vector<Hit>& h) {
        return meanVel(h, [](const Hit& x) { return x.art == Articulation::HiHatClosed && x.gridTick % kPPQ == 0; }) -
               meanVel(h, [](const Hit& x) { return x.art == Articulation::HiHatClosed && x.gridTick % kEighth != 0; });
    };
    auto hh = sweep(c, &HumanizeSettings::hiHatArticulation, 0);
    CHECK(hatShape(hh.second) > hatShape(hh.first) + 8);

    auto crash = [](const Hit& x) { return x.art == Articulation::Crash1; };
    auto cy = sweep(c, &HumanizeSettings::cymbalAccents, 0);
    CHECK(meanVel(cy.second, crash) > meanVel(cy.first, crash) + 15);
}

TEST("humanize controls: flam width, roll crescendo, groove feel, performance intensity") {
    auto c = context(HumanizeProfile::TightStudio);
    auto flamGap = [](const std::vector<Hit>& h) {
        double s = 0;
        int n = 0;
        for (const auto& g : h) {
            if (!g.has(kFlagGrace)) continue;
            for (const auto& m : h)
                if (!m.has(kFlagGrace) && m.gridTick == g.gridTick && m.art == Articulation::SnareCenter) { s += static_cast<double>(m.tick - g.tick); ++n; }
        }
        return s / n;
    };
    auto f = sweep(c, &HumanizeSettings::flamWidth, 0);
    CHECK(flamGap(f.first) > 0);
    CHECK(flamGap(f.second) > 2.5 * flamGap(f.first));

    c.settings.velocityVariation = 0;
    auto rollRise = [](const std::vector<Hit>& h) {
        return meanVel(h, [](const Hit& x) { return x.has(kFlagFill) && x.gridTick % (4 * kPPQ) >= 15 * kSixteenth; }) -
               meanVel(h, [](const Hit& x) { return x.has(kFlagFill) && x.gridTick % (4 * kPPQ) == 12 * kSixteenth; });
    };
    auto r = sweep(c, &HumanizeSettings::rollShape, 0);
    CHECK(std::fabs(rollRise(r.first)) < 4);
    CHECK(rollRise(r.second) > 10);

    c.settings.tightness = 0.3;
    c.settings.timingVariation = 0;
    auto layBack = [](const std::vector<Hit>& h) {
        double s = 0;
        int n = 0;
        for (const auto& x : h) if (isBackbeat(x)) { s += static_cast<double>(x.tick - x.gridTick); ++n; }
        return s / n;
    };
    auto gf = sweep(c, &HumanizeSettings::grooveFeel, 0);
    // Feel 0 removes the genre's lay-back; feel 1 doubles it (6 ms at 160 BPM ≈ 15 ticks, × 0.7 looseness).
    CHECK(layBack(gf.second) - layBack(gf.first) > 15.0);

    auto pi = sweep(c, &HumanizeSettings::performanceIntensity, 0);
    CHECK(meanVel(pi.second, isKick) > meanVel(pi.first, isKick) + 6);
}

TEST("humanize profiles: every genre and profile gives valid, playable songs") {
    for (int g = 0; g < kGenreCount; ++g) {
        for (int p = 1; p < kHumanizeProfileCount; ++p) {
            GenerationSettings s;
            s.genre = static_cast<Genre>(g);
            s.bpm = genreProfile(s.genre).bpmDefault;
            s.seed = 900 + static_cast<uint64_t>(g * 10 + p);
            applyHumanizeProfile(static_cast<HumanizeProfile>(p), s.humanize);
            s.humanize.amount = 1.0;
            Song song = Generator::autoArrange(s, 40);
            Generator::generateAll(song);
            for (size_t i = 0; i < song.sections.size(); ++i) validateSection(song, i);
        }
    }
}

TEST("humanize settings: profile and every control survive a save; old files load") {
    GenerationSettings s;
    applyHumanizeProfile(HumanizeProfile::AggressiveMetal, s.humanize);
    s.humanize.amount = 0.8;
    auto back = settingsFromJson(settingsToJson(s));
    CHECK(back.humanize.profile == HumanizeProfile::AggressiveMetal);
    CHECK(std::fabs(back.humanize.amount - 0.8) < 1e-9);
    CHECK(std::fabs(back.humanize.cymbalAccents - s.humanize.cymbalAccents) < 1e-9);
    CHECK(std::fabs(back.humanize.performanceIntensity - s.humanize.performanceIntensity) < 1e-9);
    s.humanize.rollShape = 0.123;
    s.humanize.profile = HumanizeProfile::Custom;
    back = settingsFromJson(settingsToJson(s));
    CHECK(back.humanize.profile == HumanizeProfile::Custom);
    CHECK(std::fabs(back.humanize.rollShape - 0.123) < 1e-9);
    // A Metalidim 0.6 file has no profile and only four controls.
    Json old = Json::object();
    Json h = Json::object();
    h["amount"] = 0.5;
    h["tightness"] = 0.9;
    old["humanize"] = h;
    back = settingsFromJson(old);
    CHECK(std::fabs(back.humanize.tightness - 0.9) < 1e-9);
    CHECK(back.humanize.profile == HumanizeProfile::Custom);
}
