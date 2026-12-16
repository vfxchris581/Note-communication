#pragma once
// Everything the user can control about generation.
#include <string>
#include <vector>

#include "notecomm/Types.h"

namespace nc {

enum class Genre : uint8_t {
    HeavyMetal, Thrash, Death, TechDeath, Progressive, Metalcore, Deathcore, Black, Power,
    Groove, Djent, Industrial, Doom, MeloDeath, Grindcore, Hardcore, Count
};
constexpr int kGenreCount = static_cast<int>(Genre::Count);
const char* genreId(Genre g);
const char* genreName(Genre g);
bool genreFromId(const std::string& s, Genre& out);

enum class SectionType : uint8_t {
    Intro, Verse, PreChorus, Chorus, Bridge, Breakdown, Solo, Interlude, Outro, Ending, Count
};
constexpr int kSectionTypeCount = static_cast<int>(SectionType::Count);
const char* sectionTypeId(SectionType t);
const char* sectionTypeName(SectionType t);
bool sectionTypeFromId(const std::string& s, SectionType& out);

enum class GrooveStyle : uint8_t {
    Auto,             // let the genre profile choose
    StraightBeat,     // 8th-note backbeat groove
    HalfTime,         // snare on 3
    DoubleTime,       // doubled backbeat with pickups
    ThrashSkank,      // kick+cymbal downbeats, snare upbeats
    DBeat,            // hardcore d-beat
    DoubleBass,       // continuous double bass under a backbeat
    Gallop,           // galloping kick figures
    Blast,            // blast beat (see BlastStyle)
    Breakdown,        // half-time, riff-locked kicks, china/crash quarters
    Djent,            // polymetric riff-locked kick motif
    Polyrhythm,       // cymbal grouping against the meter
    Doom,             // slow half-time with washes
    TomGroove,        // tribal floor-tom groove
    Count
};
constexpr int kGrooveStyleCount = static_cast<int>(GrooveStyle::Count);
const char* grooveStyleId(GrooveStyle g);
const char* grooveStyleName(GrooveStyle g);
bool grooveStyleFromId(const std::string& s, GrooveStyle& out);

enum class BlastStyle : uint8_t {
    Auto, Traditional, Alternate, Bomb, Gravity, Hyper, KickSnareAlternating, SnareLed, CymbalLed, Hammer,
    Technical, Count
};
constexpr int kBlastStyleCount = static_cast<int>(BlastStyle::Count);
const char* blastStyleId(BlastStyle b);
const char* blastStyleName(BlastStyle b);
bool blastStyleFromId(const std::string& s, BlastStyle& out);

enum class KickPattern : uint8_t {
    Auto, Groove, Straight16, Straight32, Triplet16, Triplet32, Gallop, ReverseGallop, Alternating8,
    Bursts, Syncopated, KickCymbal, VariableSpeed, Count
};
constexpr int kKickPatternCount = static_cast<int>(KickPattern::Count);
const char* kickPatternId(KickPattern k);
const char* kickPatternName(KickPattern k);
bool kickPatternFromId(const std::string& s, KickPattern& out);

enum class CymbalVoice : uint8_t { Auto, HiHatClosed, HiHatOpen, Ride, RideBell, China, Crash, Stack, Count };
const char* cymbalVoiceId(CymbalVoice c);
bool cymbalVoiceFromId(const std::string& s, CymbalVoice& out);

enum class FillStyle : uint8_t {
    Auto, SnareRoll, TomRun, KickSnareLinear, DoubleBassUnder, Sixteenth, ThirtySecond, Triplet, Technical,
    BlastTransition, CymbalStabs, Progressive, TomCombo, Ending, Count
};
constexpr int kFillStyleCount = static_cast<int>(FillStyle::Count);
const char* fillStyleId(FillStyle f);
const char* fillStyleName(FillStyle f);
bool fillStyleFromId(const std::string& s, FillStyle& out);

// Controls that can be set globally and overridden per section. All 0..1 unless noted.
struct PerformanceControls {
    double intensity = 0.7;          // overall drummer intensity
    double grooveComplexity = 0.5;
    double technicalDifficulty = 0.5;
    double doubleBass = 0.5;         // double-bass intensity / density
    double blast = 0.5;              // blast intensity / speed preference
    double snareComplexity = 0.5;    // ghosts, extra snare hits
    double cymbalActivity = 0.5;     // cymbal rate and accents
    double tomActivity = 0.4;
    double fillFrequency = 0.5;
    double fillLength = 0.5;
    double fillIntensity = 0.6;
    double fillComplexity = 0.5;
};

// Named drummer characters. Choosing one sets every humanization control below except the
// overall amount; changing any control afterwards turns the profile into Custom.
enum class HumanizeProfile : uint8_t {
    Custom, TightStudio, TechnicalMetal, AggressiveMetal, NaturalLive, MachineTight, LooseHuman, Count
};
constexpr int kHumanizeProfileCount = static_cast<int>(HumanizeProfile::Count);
const char* humanizeProfileId(HumanizeProfile p);
const char* humanizeProfileName(HumanizeProfile p);
const char* humanizeProfileDescription(HumanizeProfile p);
bool humanizeProfileFromId(const std::string& s, HumanizeProfile& out);

// All 0..1. Every control is scaled by `amount`, so amount 0 is the exact programmed part.
struct HumanizeSettings {
    HumanizeProfile profile = HumanizeProfile::TightStudio;
    double amount = 0.6;             // 0 % = programmed, 100 % = fully performed
    double tightness = 0.82;          // 1 = perfectly quantized timing, 0 = loose
    double timingVariation = 0.45;   // size of the drummer's micro-timing drift and jitter
    double velocityVariation = 0.45;  // size of stroke-to-stroke dynamics
    double accentStrength = 0.55;     // contrast between accented and unaccented strokes
    double ghostDynamics = 0.45;      // 0 = barely-there ghosts, 1 = clearly audible ghosts
    double kickConsistency = 0.8;    // 1 = every kick the same, 0 = dynamic feet
    double snareConsistency = 0.75;   // 1 = identical backbeats, 0 = varied backbeats
    double hiHatArticulation = 0.55;  // shoulder-on-the-beat / tip-on-the-offbeat shaping
    double cymbalAccents = 0.5;      // how hard crashes, chinas and stacks are hit
    double flamWidth = 0.35;          // 0 = tight flams, 1 = open flams
    double rollShape = 0.45;          // 0 = flat rolls, 1 = strong crescendo through fills
    double grooveFeel = 0.5;         // scales the genre's laid-back snare / pushed cymbal feel
    double performanceIntensity = 0.55;  // overall attack: 0 = relaxed, 1 = digging in
    bool ghostNotes = true;
    bool flams = true;
};

// Sets every control of `s` (except amount, ghostNotes and flams) to the profile's values.
void applyHumanizeProfile(HumanizeProfile p, HumanizeSettings& s);
// The profile whose values `s` matches, or Custom.
HumanizeProfile matchHumanizeProfile(const HumanizeSettings& s);

// Per-section overrides. "Auto" values fall back to the genre profile.
struct SectionParams {
    GrooveStyle groove = GrooveStyle::Auto;
    BlastStyle blast = BlastStyle::Auto;
    KickPattern kick = KickPattern::Auto;
    CymbalVoice cymbal = CymbalVoice::Auto;
    FillStyle fill = FillStyle::Auto;
    int cymbalRate = 0;              // 0 auto, else notes per beat (1, 2, 4)
    bool fillAtEnd = true;           // transition fill at the end of the section
    int fillPulses = 0;              // length of the end fill in felt beats (0 = automatic)
    bool crashOnEntry = true;        // crash on the first downbeat
    bool hasControls = false;        // if true, `controls` overrides the song controls
    PerformanceControls controls;
};

struct GenerationSettings {
    Genre genre = Genre::Death;
    double bpm = 180;
    TimeSignature timeSig;
    SkillLevel skill = SkillLevel::Professional;
    KitConfig kit;
    PerformanceControls controls;
    HumanizeSettings humanize;
    bool leadRightFoot = true;
    uint64_t seed = 1;
};

}  // namespace nc
