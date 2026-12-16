// Humanization profiles: named drummer characters that set every humanization control at once.
#include <array>
#include <cmath>
#include <cstring>

#include "notecomm/Params.h"

namespace nc {

namespace {

struct ProfileDef {
    HumanizeProfile profile;
    const char* id;
    const char* name;
    const char* description;
    // tightness, timing, velocity, accent, ghost, kick, snare, hat, cymbal, flam, roll, groove, intensity
    std::array<double, 13> v;
};

// Values were set by ear against reference grooves at 90, 160 and 240 BPM. Fast, technical
// players get tighter timing and flatter feet; live and loose players drift more, accent more
// unevenly and open their flams. Machine-Tight keeps only the musical dynamics.
const ProfileDef kProfiles[] = {
    {HumanizeProfile::Custom, "custom", "Custom", "Your own settings.",
     {0.82, 0.45, 0.45, 0.55, 0.45, 0.80, 0.75, 0.55, 0.50, 0.35, 0.45, 0.50, 0.55}},
    {HumanizeProfile::TightStudio, "tight_studio", "Tight Studio Drummer",
     "A session drummer playing to a click: tight but alive, even feet, consistent backbeats.",
     {0.82, 0.45, 0.45, 0.55, 0.45, 0.80, 0.75, 0.55, 0.50, 0.35, 0.45, 0.50, 0.55}},
    {HumanizeProfile::TechnicalMetal, "technical_metal", "Technical Metal Drummer",
     "Precise and controlled for fast, intricate parts: very flat double bass, tight flams, little drift.",
     {0.88, 0.35, 0.35, 0.45, 0.35, 0.90, 0.80, 0.45, 0.45, 0.25, 0.35, 0.35, 0.60}},
    {HumanizeProfile::AggressiveMetal, "aggressive_metal", "Aggressive Metal Drummer",
     "Hits hard and digs in: big accents, loud cymbals, crescendo fills, a slightly pushed feel.",
     {0.72, 0.55, 0.55, 0.80, 0.40, 0.75, 0.60, 0.65, 0.85, 0.45, 0.70, 0.60, 0.90}},
    {HumanizeProfile::NaturalLive, "natural_live", "Natural Live Drummer",
     "A real player on stage: breathing tempo, dynamic feet, audible ghost notes and hi-hat shaping.",
     {0.55, 0.70, 0.70, 0.60, 0.65, 0.45, 0.45, 0.70, 0.60, 0.60, 0.60, 0.75, 0.55}},
    {HumanizeProfile::MachineTight, "machine_tight", "Machine-Tight Metal",
     "Modern edited metal: on the grid, identical kicks and snares, only light musical dynamics.",
     {0.98, 0.10, 0.10, 0.30, 0.30, 1.00, 1.00, 0.20, 0.40, 0.15, 0.20, 0.10, 0.60}},
    {HumanizeProfile::LooseHuman, "loose_human", "Loose Human Performance",
     "A relaxed, behind-the-beat player: wide timing, open flams, uneven dynamics.",
     {0.30, 0.90, 0.85, 0.55, 0.70, 0.30, 0.35, 0.75, 0.55, 0.80, 0.55, 0.90, 0.45}},
};

const ProfileDef& def(HumanizeProfile p) {
    for (const auto& d : kProfiles)
        if (d.profile == p) return d;
    return kProfiles[0];
}

std::array<double*, 13> fields(HumanizeSettings& s) {
    return {&s.tightness, &s.timingVariation, &s.velocityVariation, &s.accentStrength, &s.ghostDynamics,
            &s.kickConsistency, &s.snareConsistency, &s.hiHatArticulation, &s.cymbalAccents, &s.flamWidth,
            &s.rollShape, &s.grooveFeel, &s.performanceIntensity};
}

}  // namespace

const char* humanizeProfileId(HumanizeProfile p) { return def(p).id; }
const char* humanizeProfileName(HumanizeProfile p) { return def(p).name; }
const char* humanizeProfileDescription(HumanizeProfile p) { return def(p).description; }

bool humanizeProfileFromId(const std::string& s, HumanizeProfile& out) {
    for (const auto& d : kProfiles)
        if (s == d.id) { out = d.profile; return true; }
    return false;
}

void applyHumanizeProfile(HumanizeProfile p, HumanizeSettings& s) {
    s.profile = p;
    if (p == HumanizeProfile::Custom) return;  // keep the current values
    const auto f = fields(s);
    for (size_t i = 0; i < f.size(); ++i) *f[i] = def(p).v[i];
}

HumanizeProfile matchHumanizeProfile(const HumanizeSettings& s) {
    HumanizeSettings copy = s;
    const auto f = fields(copy);
    for (const auto& d : kProfiles) {
        if (d.profile == HumanizeProfile::Custom) continue;
        bool same = true;
        for (size_t i = 0; i < f.size() && same; ++i) same = std::abs(*f[i] - d.v[i]) < 1e-3;
        if (same) return d.profile;
    }
    return HumanizeProfile::Custom;
}

}  // namespace nc
