#include "notecomm/Humanizer.h"

#include <algorithm>
#include <cmath>

#include "notecomm/Random.h"

namespace nc {

Humanizer::Humanizer(HumanizeContext ctx) : c_(ctx) {}

void Humanizer::apply(std::vector<Hit>& hits) const {
    const HumanizeSettings& s = c_.settings;
    const SkillLimits lim = limitsFor(c_.skill);
    Rng rng(hashCombine(c_.seed, 0x48554D41ull));

    const double amount = std::clamp(s.amount, 0.0, 1.0);
    const double tScale = (1.0 - std::clamp(s.tightness, 0.0, 1.0)) * (0.35 + 0.65 * s.timingVariation) * amount;
    const double vScale = std::clamp(s.velocityVariation, 0.0, 1.0) * amount;
    const double attack = (std::clamp(s.performanceIntensity, 0.0, 1.0) - 0.5) * amount;
    const double intensityGain = 0.84 + 0.2 * std::clamp(c_.intensity, 0.0, 1.0) + 0.14 * attack;
    // The genre sets how flat metal kicks are; the kick-consistency control bends it either way
    // (0.5 keeps the genre, 1 makes every kick identical, 0 makes the feet fully dynamic).
    const double userKick = std::clamp(s.kickConsistency, 0.0, 1.0);
    const double kickCons = userKick >= 0.5 ? c_.kickConsistency + (1.0 - c_.kickConsistency) * (userKick - 0.5) * 2.0
                                            : c_.kickConsistency * userKick * 2.0;
    const double snareCons = std::clamp(s.snareConsistency, 0.0, 1.0);
    const double accent = (std::clamp(s.accentStrength, 0.0, 1.0) - 0.5) * 2.0 * amount;  // -1..1
    const double ghostGain = 1.0 + (std::clamp(s.ghostDynamics, 0.0, 1.0) - 0.5) * 0.5 * amount;
    const double hatShape = std::clamp(s.hiHatArticulation, 0.0, 1.0) * amount;
    const double cymbalGain = (std::clamp(s.cymbalAccents, 0.0, 1.0) - 0.5) * 24.0 * amount;
    const double rollGain = std::clamp(s.rollShape, 0.0, 1.0) * 18.0 * amount;
    const double feelScale = 2.0 * std::clamp(s.grooveFeel, 0.0, 1.0);

    // Rolls and fills: where each fill stroke sits in its phrase (0 = first, 1 = last), so the
    // dynamics can build towards the landing instead of wobbling at random.
    std::vector<double> fillPhase(hits.size(), -1.0);
    {
        size_t start = hits.size();
        Tick prev = 0;
        auto close = [&](size_t end) {
            if (start >= hits.size()) return;
            const Tick a = hits[start].gridTick, b = hits[end - 1].gridTick;
            for (size_t k = start; k < end; ++k) {
                const Hit& f = hits[k];
                if (!(f.flags & kFlagFill) || f.flags & kFlagGrace) continue;
                if (groupOf(f.art) != TrackGroup::Snare && groupOf(f.art) != TrackGroup::Toms) continue;
                fillPhase[k] = b > a ? static_cast<double>(f.gridTick - a) / static_cast<double>(b - a) : 1.0;
            }
            start = hits.size();
        };
        for (size_t k = 0; k < hits.size(); ++k) {
            const bool fill = (hits[k].flags & kFlagFill) != 0;
            if (fill && start < hits.size() && hits[k].gridTick - prev > kPPQ) close(k);
            if (fill && start >= hits.size()) start = k;
            if (!fill && start < hits.size() && hits[k].gridTick - prev > kSixteenth) close(k);
            if (fill) prev = hits[k].gridTick;
        }
        close(hits.size());
    }
    size_t index = 0;
    const double msToTicks = c_.bpm / 60.0 * kPPQ / 1000.0;

    // Correlated processes.
    double bandDrift = 0;                 // shared by all limbs (the drummer's internal clock)
    double limbDrift[4] = {0, 0, 0, 0};
    double dynDrift[4] = {0, 0, 0, 0};    // slow dynamic swell per limb
    Tick lastTick[4] = {-1, -1, -1, -1};
    Tick lastGrid[4] = {-1, -1, -1, -1};
    double kickRunStart = -1;             // seconds
    Tick lastKickGrid = -100000;
    Tick lastDriftGrid = -1;

    for (Hit& h : hits) {
        const size_t hi = index++;
        if (h.flags & kFlagGrace) continue;  // positioned relative to their main stroke below
        const int li = h.limb == Limb::None ? 0 : std::min(3, static_cast<int>(h.limb));
        const double tSec = ticksToSeconds(h.gridTick, c_.bpm);

        // Advance correlated noise once per new grid position.
        if (h.gridTick != lastDriftGrid) {
            bandDrift = 0.97 * bandDrift + rng.gaussian() * 0.35;
            for (int i = 0; i < 4; ++i) {
                limbDrift[i] = 0.8 * limbDrift[i] + rng.gaussian() * 0.45;
                dynDrift[i] = 0.9 * dynDrift[i] + rng.gaussian() * 0.5;
            }
            lastDriftGrid = h.gridTick;
        }

        // ---------------- Velocity ----------------
        double v = h.baseVelocity * intensityGain;
        const bool ghost = (h.flags & kFlagGhost) || h.art == Articulation::SnareGhost;
        const bool isKick = h.art == Articulation::Kick;
        const TrackGroup grp = groupOf(h.art);
        double sd = lim.velocitySd * vScale;
        if (isKick) sd *= 1.0 - 0.9 * kickCons;
        if (grp == TrackGroup::Snare && !ghost) sd *= 1.0 - 0.8 * snareCons;
        if (ghost) sd *= 0.6;
        // Accent placement: accented strokes stand out, the strokes between them settle back.
        const bool accented = (h.flags & (kFlagAccent | kFlagBackbeat)) != 0;
        if (accented && !ghost) v += accent * 8.0;
        else if (!ghost && isHand(h.limb) && !isCymbal(h.art)) v -= accent * 3.0;
        if (ghost) v *= ghostGain;
        // Hi-hat / ride articulation: shoulder on the beat, lighter tip on the subdivisions.
        if (grp == TrackGroup::HiHat || h.art == Articulation::RideBow || h.art == Articulation::RideEdge) {
            if (h.art != Articulation::HiHatPedal && h.art != Articulation::HiHatPedalSplash) {
                const Tick pos = h.gridTick % kPPQ;
                if (pos == 0) v += 6.0 * hatShape;
                else if (pos == kEighth) v -= 2.0 * hatShape;
                else v -= 5.0 * hatShape;
            }
        }
        // Crashes, chinas, splashes and stacks.
        if (h.art == Articulation::Crash1 || h.art == Articulation::Crash2 || h.art == Articulation::China ||
            h.art == Articulation::Splash || h.art == Articulation::Stack)
            v += cymbalGain;
        // Rolls build towards the landing.
        if (fillPhase[hi] >= 0) v += (fillPhase[hi] - 0.5) * rollGain;
        v += dynDrift[li] * sd * 0.6;
        v += rng.gaussian() * sd * 0.8;
        // Hand and foot balance.
        if (h.limb == Limb::LeftHand && !(h.flags & (kFlagBackbeat | kFlagAccent))) v -= 2.0 * amount;
        if (isKick && isFoot(h.limb)) {
            const bool lead = (h.limb == Limb::RightFoot) == c_.leadRightFoot;
            v += (lead ? 1.5 : -1.5) * amount * (1.0 - 0.8 * kickCons);
            // Long double-bass runs: slight fatigue sag with recovery.
            if (h.gridTick - lastKickGrid <= kEighth) {
                if (kickRunStart < 0) kickRunStart = tSec;
                const double run = tSec - kickRunStart;
                const double skillRes = 1.0 - 0.15 * static_cast<int>(c_.skill);
                v -= std::min(5.0, run * 0.5) * amount * skillRes * (1.0 - 0.8 * kickCons);
                v += std::sin(run * 2.1) * 1.5 * amount * (1.0 - kickCons);
            } else {
                kickRunStart = -1;
            }
            lastKickGrid = h.gridTick;
        }
        int vel = static_cast<int>(std::lround(v));
        if (ghost) vel = std::clamp(vel, 18, 58);
        else vel = std::clamp(vel, (h.flags & kFlagFill) ? 50 : 40, 127);
        h.velocity = static_cast<uint8_t>(vel);

        // ---------------- Timing ----------------
        double ms = 0;
        switch (grp) {
            case TrackGroup::Kick: ms += c_.feel.kickMs; break;
            case TrackGroup::Snare: ms += ghost ? c_.feel.snareMs * 0.3 : c_.feel.snareMs; break;
            case TrackGroup::Toms: ms += c_.feel.tomMs; break;
            default: ms += c_.feel.cymbalMs; break;
        }
        ms *= amount * (1.0 - std::clamp(s.tightness, 0.0, 1.0)) * feelScale;
        double jitterSd = lim.timingSdMs;
        // Fast streams are tighter in absolute terms.
        if (lastGrid[li] >= 0) {
            const double gapMs = ticksToSeconds(h.gridTick - lastGrid[li], c_.bpm) * 1000.0;
            if (gapMs < 90) jitterSd *= std::max(0.35, gapMs / 90.0);
        }
        ms += (bandDrift * 1.2 + limbDrift[li] * 1.0) * (lim.timingSdMs / 5.0) * tScale * 2.0;
        ms += rng.gaussian() * jitterSd * tScale * 0.6;
        // Accents land firmly; ghost notes float slightly late.
        if (ghost) ms += 2.0 * tScale;
        Tick t = h.gridTick + static_cast<Tick>(std::lround(ms * msToTicks));
        // Keep strokes on one limb in order with at least half their written spacing.
        if (h.limb != Limb::None && lastTick[li] >= 0 && h.gridTick > lastGrid[li]) {
            const Tick minGap = std::max<Tick>(1, (h.gridTick - lastGrid[li]) / 2);
            if (t < lastTick[li] + minGap) t = lastTick[li] + minGap;
        }
        if (h.limb != Limb::None && h.gridTick == lastGrid[li]) t = std::max(t, lastTick[li]);
        h.tick = std::max<Tick>(0, t);
        if (h.limb != Limb::None) { lastTick[li] = h.tick; lastGrid[li] = h.gridTick; }
    }

    // Grace notes: a natural flam spacing before the main stroke they belong to.
    for (Hit& h : hits) {
        if (!(h.flags & kFlagGrace)) continue;
        Tick mainTick = h.gridTick;
        for (const Hit& m : hits)
            if (!(m.flags & kFlagGrace) && m.gridTick == h.gridTick && isHandPlayed(m.art) && m.limb != h.limb) { mainTick = m.tick; break; }
        // Flam spacing follows the flam-width control; a little natural spread on top.
        const double flamMs = (8.0 + 26.0 * std::clamp(s.flamWidth, 0.0, 1.0)) * (1.0 + (rng.uniform() - 0.5) * 0.3 * amount);
        h.tick = std::max<Tick>(0, mainTick - std::max<Tick>(1, static_cast<Tick>(std::lround(flamMs * msToTicks))));
        int gv = static_cast<int>(h.baseVelocity * intensityGain + rng.gaussian() * 3.0 * vScale);
        h.velocity = static_cast<uint8_t>(std::clamp(gv, 20, 90));
    }
}

}  // namespace nc
