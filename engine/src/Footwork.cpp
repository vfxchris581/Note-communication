// Section post-passes for the per-drum controls: how the feet share the kicks, where the
// hi-hat opens, what the hi-hat foot plays, and choked cymbal stabs. They run after the groove
// and fills are written and before the physical model, which still has the final word on what
// a drummer can play. Notes the user placed (kFlagUser) are never changed.
#include <algorithm>

#include "Patterns.h"
#include "notecomm/Performance.h"

namespace nc {
namespace detail {

namespace {
bool generatedKick(const Hit& h) { return h.art == Articulation::Kick && !(h.flags & (kFlagUser | kFlagEnding)); }
bool handHat(Articulation a) {
    return a == Articulation::HiHatClosed || a == Articulation::HiHatTight || a == Articulation::HiHatOpen;
}
Limb otherFoot(Limb f) { return f == Limb::RightFoot ? Limb::LeftFoot : Limb::RightFoot; }
}  // namespace

bool applyFootPattern(std::vector<Hit>& hits, FootPattern pattern, bool leadRight, const KitConfig& kit, const SkillLimits& lim,
                      double bpm) {
    if (pattern == FootPattern::Auto) return false;
    sortHits(hits);
    std::vector<size_t> kicks;
    for (size_t i = 0; i < hits.size(); ++i) if (generatedKick(hits[i])) kicks.push_back(i);
    if (kicks.empty()) return true;
    const Limb lead = leadRight ? Limb::RightFoot : Limb::LeftFoot;
    // Closest two kicks on one foot that this drummer can play (a short burst of two allowed).
    const Tick oneFootGap = secondsToTicks(1.0 / lim.footPerSec, bpm);
    const Tick pairGap = static_cast<Tick>(static_cast<double>(oneFootGap) / 1.25);

    if (!kit.doublePedal || pattern == FootPattern::SingleFoot) {
        // One foot plays everything; thin out what one foot cannot keep up with.
        const Limb foot = kit.doublePedal ? lead : Limb::RightFoot;
        // An accented kick (downbeat, crash, stab) wins over an unaccented one just before it.
        std::vector<size_t> kept, drop;
        for (size_t k : kicks) {
            Hit& h = hits[k];
            if (!kept.empty() && h.gridTick - hits[kept.back()].gridTick < oneFootGap) {
                const bool prevAccent = (hits[kept.back()].flags & kFlagAccent) != 0;
                if ((h.flags & kFlagAccent) && !prevAccent) { drop.push_back(kept.back()); kept.back() = k; h.limb = foot; }
                else drop.push_back(k);
                continue;
            }
            h.limb = foot;
            kept.push_back(k);
        }
        std::sort(drop.begin(), drop.end());
        for (auto it = drop.rbegin(); it != drop.rend(); ++it) hits.erase(hits.begin() + static_cast<std::ptrdiff_t>(*it));
        return true;
    }

    switch (pattern) {
        case FootPattern::Alternate:
            for (size_t i = 0; i < kicks.size(); ++i) hits[kicks[i]].limb = i % 2 == 0 ? lead : otherFoot(lead);
            break;
        case FootPattern::LeadOnBeats: {
            Limb prev = Limb::None;
            Tick prevT = -kPPQ * 64;
            for (size_t k : kicks) {
                Hit& h = hits[k];
                Limb f = h.gridTick % kPPQ == 0 ? lead : otherFoot(lead);
                // Never ask one foot for two kicks closer than it can play.
                if (f == prev && h.gridTick - prevT < oneFootGap) f = otherFoot(f);
                h.limb = f;
                prev = f;
                prevT = h.gridTick;
            }
            break;
        }
        case FootPattern::Doubles: {
            // R R L L: only where each foot can play its pair; otherwise alternate that stretch.
            Tick prevT = -kPPQ * 64;
            int pos = 0;
            for (size_t i = 0; i < kicks.size(); ++i) {
                Hit& h = hits[kicks[i]];
                const Tick gap = h.gridTick - prevT;
                if (gap > kPPQ) pos = 0;  // a new run starts with the lead foot
                Limb f = (pos / 2) % 2 == 0 ? lead : otherFoot(lead);
                if (pos % 2 == 1 && gap < pairGap) f = otherFoot(f);  // too fast for a pair: alternate
                h.limb = f;
                prevT = h.gridTick;
                ++pos;
            }
            break;
        }
        default: break;
    }
    return true;
}

void applyHatOpening(std::vector<Hit>& hits, HatOpening opening, const Meter& m, int bars) {
    if (opening == HatOpening::Auto) return;
    const Tick bar = m.barTicks();
    for (Hit& h : hits) {
        if (!handHat(h.art) || (h.flags & (kFlagUser | kFlagFill | kFlagEnding))) continue;
        const Tick inBar = h.gridTick % bar;
        const int barNo = static_cast<int>(h.gridTick / bar);
        bool open = false;
        switch (opening) {
            case HatOpening::None: open = false; break;
            case HatOpening::Offbeats: open = inBar % kPPQ == kEighth; break;
            case HatOpening::BarEnd: open = inBar == bar - kEighth; break;
            case HatOpening::TwoBarEnd: open = inBar == bar - kEighth && (barNo % 2 == 1 || barNo == bars - 1); break;
            case HatOpening::Beat4And: open = inBar == bar - kEighth || (bar >= 2 * kPPQ && inBar == kPPQ + kEighth); break;
            default: break;
        }
        h.art = open ? Articulation::HiHatOpen : (h.art == Articulation::HiHatOpen ? Articulation::HiHatClosed : h.art);
        if (open) h.flags |= kFlagAccent;
    }
}

void applyHatFoot(std::vector<Hit>& hits, HatFoot foot, const Meter& m, int bars, const KitConfig& kit) {
    if (foot == HatFoot::Auto) return;
    // Replace the generator's own pedal notes with the chosen pattern.
    hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit& h) {
                   return (h.art == Articulation::HiHatPedal || h.art == Articulation::HiHatPedalSplash) && !(h.flags & kFlagUser);
               }),
               hits.end());
    if (foot == HatFoot::None) return;
    const bool splash = foot == HatFoot::SplashTwoFour || foot == HatFoot::SplashOffbeats;
    const Tick len = m.barTicks() * bars;
    // Positions where the left foot is on the kick pedal, or a hand is on the hi-hat (a foot
    // splash needs the hat free): the foot skips those.
    std::vector<Tick> busy;
    for (const Hit& h : hits) {
        if (h.art == Articulation::Kick && h.limb == Limb::LeftFoot && kit.doublePedal) busy.push_back(h.gridTick);
        if (splash && handHat(h.art)) busy.push_back(h.gridTick);
    }
    std::sort(busy.begin(), busy.end());
    auto isBusy = [&](Tick t) {
        auto it = std::lower_bound(busy.begin(), busy.end(), t - kSixteenth + 1);
        return it != busy.end() && *it < t + kSixteenth;
    };
    std::vector<Hit> add;
    for (Tick beat = 0; beat < len; beat += kPPQ) {
        const int beatInBar = static_cast<int>((beat % m.barTicks()) / kPPQ);
        Tick t = -1;
        switch (foot) {
            case HatFoot::Quarters: t = beat; break;
            case HatFoot::Offbeats: case HatFoot::SplashOffbeats: t = beat + kEighth; break;
            case HatFoot::SplashTwoFour: if (beatInBar % 2 == 1) t = beat; break;
            default: break;
        }
        if (t < 0 || t >= len || isBusy(t)) continue;
        Hit h;
        h.tick = h.gridTick = t;
        h.art = splash ? Articulation::HiHatPedalSplash : Articulation::HiHatPedal;
        h.limb = Limb::LeftFoot;
        h.velocity = h.baseVelocity = static_cast<uint8_t>(splash ? 88 : 72);
        h.length = kPPQ / 8;
        add.push_back(h);
    }
    hits.insert(hits.end(), add.begin(), add.end());
    sortHits(hits);
}

void applyChokes(std::vector<Hit>& hits, const KitConfig& kit, Tick len) {
    sortHits(hits);
    std::vector<Hit> add;
    for (size_t i = 0; i < hits.size(); ++i) {
        const Hit& h = hits[i];
        if (!(h.flags & kFlagAccent) || (h.flags & (kFlagEnding | kFlagUser))) continue;
        Articulation choke;
        if (h.art == Articulation::Crash1) choke = Articulation::Crash1Choke;
        else if (h.art == Articulation::Crash2 && kit.hasSecondCrash) choke = Articulation::Crash2Choke;
        else continue;
        // A stab: the same hand plays nothing else for a beat, so it can grab the cymbal an 8th later.
        const Tick grab = h.gridTick + kEighth;
        if (grab + kEighth > len) continue;
        bool rest = true;
        for (size_t j = i + 1; j < hits.size() && hits[j].gridTick < h.gridTick + kPPQ; ++j)
            if (hits[j].limb == h.limb && (isCymbal(hits[j].art) || hits[j].gridTick < grab + kSixteenth)) { rest = false; break; }
        if (!rest) continue;
        Hit c;
        c.tick = c.gridTick = grab;
        c.art = choke;
        c.limb = h.limb;
        c.velocity = c.baseVelocity = 90;
        c.length = kPPQ / 8;
        add.push_back(c);
    }
    hits.insert(hits.end(), add.begin(), add.end());
    sortHits(hits);
}

}  // namespace detail
}  // namespace nc
